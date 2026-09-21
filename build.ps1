[CmdletBinding()]
param(
    [ValidateSet('debug', 'release')]
    [string]$Configuration = 'release',
    [switch]$Deploy,
    [switch]$RunTests,
    [ValidatePattern('^[A-Za-z0-9._-]+$')]
    [string]$DeployFolder = 'MusicSystem'
)

$ErrorActionPreference = 'Stop'

$repositoryRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
$projectFile = Join-Path $repositoryRoot 'Music\Music.pro'
$buildDirectory = Join-Path $repositoryRoot ("build\" + $Configuration)
$deployDirectory = Join-Path $repositoryRoot ("dist\" + $DeployFolder)

$qmakeCommand = Get-Command qmake -ErrorAction Stop
$qtInstallPrefix = (& $qmakeCommand.Source -query QT_INSTALL_PREFIX).Trim()
$qtBinDirectory = (& $qmakeCommand.Source -query QT_INSTALL_BINS).Trim()
$qtPluginDirectory = (& $qmakeCommand.Source -query QT_INSTALL_PLUGINS).Trim()

# qmake and MinGW must come from the same Qt kit.  Picking an unrelated
# mingw32-make from PATH can still compile successfully, but the deployed
# executable then fails at startup because its compiler runtime is incompatible
# with the Qt DLLs.
$pathMakeCommand = Get-Command mingw32-make -ErrorAction SilentlyContinue
$makeCommandPath = $null
$compilerBinDirectory = $null
$qtKitName = Split-Path -Leaf $qtInstallPrefix
$qtSdkRoot = Split-Path -Parent (Split-Path -Parent $qtInstallPrefix)
$qtToolsDirectory = Join-Path $qtSdkRoot 'Tools'
if (($qtKitName -like 'mingw*') -and (Test-Path -LiteralPath $qtToolsDirectory)) {
    $normalizedKitName = $qtKitName -replace '(\d)0(_\d+)$', '$1$2'
    $matchingToolchain = Get-ChildItem -LiteralPath $qtToolsDirectory -Directory |
        Where-Object {
            ($_.Name -replace '(\d)0(_\d+)$', '$1$2') -eq $normalizedKitName -and
            (Test-Path -LiteralPath (Join-Path $_.FullName 'bin\mingw32-make.exe')) -and
            (Test-Path -LiteralPath (Join-Path $_.FullName 'bin\g++.exe'))
        } |
        Select-Object -First 1
    if ($matchingToolchain) {
        $compilerBinDirectory = Join-Path $matchingToolchain.FullName 'bin'
        $makeCommandPath = Join-Path $compilerBinDirectory 'mingw32-make.exe'
    }
}

if (-not $makeCommandPath -and $pathMakeCommand) {
    $makeCommandPath = $pathMakeCommand.Source
    $compilerBinDirectory = Split-Path -Parent $makeCommandPath
}
if (-not $makeCommandPath) {
    throw "No MinGW toolchain matching $qtInstallPrefix was found, and mingw32-make is not available on PATH."
}

$requiredCompilerRuntime = @('libgcc_s_seh-1.dll', 'libstdc++-6.dll', 'libwinpthread-1.dll')
foreach ($runtimeLibrary in $requiredCompilerRuntime) {
    if (-not (Test-Path -LiteralPath (Join-Path $compilerBinDirectory $runtimeLibrary))) {
        throw "The compiler runtime '$runtimeLibrary' was not found in $compilerBinDirectory. Select a MinGW kit matching $qtInstallPrefix."
    }
}

$originalPath = $env:PATH
$env:PATH = $compilerBinDirectory + [IO.Path]::PathSeparator +
    $qtBinDirectory + [IO.Path]::PathSeparator + $originalPath
$compilerVersion = (& (Join-Path $compilerBinDirectory 'g++.exe') -dumpfullversion).Trim()
$compilerStampFile = Join-Path $buildDirectory '.compiler-toolchain'
$qmakeStashFile = Join-Path $buildDirectory '.qmake.stash'
$compilerIdentity = $compilerBinDirectory + '|' + $compilerVersion
$compilerVersionParts = $compilerVersion.Split('.')
$compilerMajorVersion = $compilerVersionParts[0]
$compilerMinorVersion = if ($compilerVersionParts.Count -gt 1) { $compilerVersionParts[1] } else { '0' }
$parallelJobs = [Math]::Max(1, [Math]::Min(8, [Environment]::ProcessorCount))
$qmakeStashMatches = $false
if (Test-Path -LiteralPath $qmakeStashFile) {
    $qmakeStash = Get-Content -LiteralPath $qmakeStashFile -Raw
    $qmakeStashMatches =
        $qmakeStash -match ("QMAKE_GCC_MAJOR_VERSION\s*=\s*" + [regex]::Escape($compilerMajorVersion)) -and
        $qmakeStash -match ("QMAKE_GCC_MINOR_VERSION\s*=\s*" + [regex]::Escape($compilerMinorVersion))
}
$toolchainChanged = (Test-Path -LiteralPath (Join-Path $buildDirectory 'Makefile')) -and
    ((-not (Test-Path -LiteralPath $compilerStampFile)) -or
     ((Get-Content -LiteralPath $compilerStampFile -Raw).Trim() -ne $compilerIdentity) -or
     (-not $qmakeStashMatches))
$oppositeConfiguration = if ($Configuration -eq 'release') { 'debug' } else { 'release' }

New-Item -ItemType Directory -Force -Path $buildDirectory | Out-Null
if ($toolchainChanged -and (Test-Path -LiteralPath $qmakeStashFile)) {
    Remove-Item -LiteralPath $qmakeStashFile -Force
}
Push-Location $buildDirectory
try {
    & $qmakeCommand.Source $projectFile '-spec' 'win32-g++' `
        "CONFIG-=$oppositeConfiguration" "CONFIG+=$Configuration"
    if ($LASTEXITCODE -ne 0) {
        throw "qmake failed with exit code $LASTEXITCODE"
    }

    if ($toolchainChanged) {
        & $makeCommandPath clean
        if ($LASTEXITCODE -ne 0) {
            throw "mingw32-make clean failed with exit code $LASTEXITCODE"
        }
    }

    & $makeCommandPath ("-j" + $parallelJobs)
    if ($LASTEXITCODE -ne 0) {
        throw "mingw32-make failed with exit code $LASTEXITCODE"
    }
    Set-Content -LiteralPath $compilerStampFile -Value $compilerIdentity -Encoding ASCII
}
finally {
    Pop-Location
    $env:PATH = $originalPath
}

$executableCandidates = @(
    (Join-Path $buildDirectory 'MusicSystem.exe'),
    (Join-Path $buildDirectory 'release\MusicSystem.exe'),
    (Join-Path $buildDirectory 'debug\MusicSystem.exe')
)
$applicationExecutable = $executableCandidates |
    Where-Object { Test-Path -LiteralPath $_ } |
    Select-Object -First 1
if (-not $applicationExecutable) {
    throw 'Build completed but MusicSystem.exe was not found.'
}

Write-Host "Built: $applicationExecutable"

if ($RunTests) {
    $testProjectFile = Join-Path $repositoryRoot 'tests\tests.pro'
    $testBuildDirectory = Join-Path $repositoryRoot 'build\tests'
    $testStashFile = Join-Path $testBuildDirectory '.qmake.stash'
    New-Item -ItemType Directory -Force -Path $testBuildDirectory | Out-Null
    if (Test-Path -LiteralPath $testStashFile) {
        Remove-Item -LiteralPath $testStashFile -Force
    }

    $env:PATH = $compilerBinDirectory + [IO.Path]::PathSeparator +
        $qtBinDirectory + [IO.Path]::PathSeparator + $originalPath
    Push-Location $testBuildDirectory
    try {
        & $qmakeCommand.Source $testProjectFile '-spec' 'win32-g++' `
            "CONFIG-=$oppositeConfiguration" "CONFIG+=$Configuration"
        if ($LASTEXITCODE -ne 0) {
            throw "test qmake failed with exit code $LASTEXITCODE"
        }

        & $makeCommandPath clean
        if ($LASTEXITCODE -ne 0) {
            throw "test clean failed with exit code $LASTEXITCODE"
        }
        & $makeCommandPath ("-j" + $parallelJobs)
        if ($LASTEXITCODE -ne 0) {
            throw "test build failed with exit code $LASTEXITCODE"
        }

        $testExecutable = Join-Path $testBuildDirectory 'MusicSystemTests.exe'
        $testResults = Join-Path $testBuildDirectory 'test-results.txt'
        & $testExecutable '-platform' 'offscreen' '-o' "$testResults,txt"
        $testExitCode = $LASTEXITCODE
        if (Test-Path -LiteralPath $testResults) {
            Get-Content -LiteralPath $testResults
        }
        if ($testExitCode -ne 0) {
            throw "tests failed with exit code $testExitCode"
        }
        Write-Host "Tests passed: $testExecutable"
    }
    finally {
        Pop-Location
        $env:PATH = $originalPath
    }
}

if (-not $Deploy) {
    return
}

$distDirectory = Join-Path $repositoryRoot 'dist'
$stagingDirectory = Join-Path $distDirectory ('.' + $DeployFolder + '-staging')
$normalizedDistDirectory = [IO.Path]::GetFullPath($distDirectory).TrimEnd('\')
$normalizedStagingDirectory = [IO.Path]::GetFullPath($stagingDirectory)
if ((Split-Path -Parent $normalizedStagingDirectory) -ne $normalizedDistDirectory) {
    throw 'Refusing to use an unexpected deployment staging path.'
}

New-Item -ItemType Directory -Force -Path $distDirectory | Out-Null
if (Test-Path -LiteralPath $stagingDirectory) {
    Remove-Item -LiteralPath $stagingDirectory -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $stagingDirectory | Out-Null
Copy-Item -LiteralPath $applicationExecutable -Destination $stagingDirectory -Force

function Copy-RequiredFile {
    param(
        [Parameter(Mandatory = $true)][string]$Source,
        [Parameter(Mandatory = $true)][string]$Destination
    )
    if (-not (Test-Path -LiteralPath $Source -PathType Leaf)) {
        throw "Required deployment file is missing: $Source"
    }
    Copy-Item -LiteralPath $Source -Destination $Destination -Force
}

$deployToolPath = Join-Path $qtBinDirectory 'windeployqt.exe'
$deploySucceeded = $false
if (Test-Path -LiteralPath $deployToolPath) {
    $env:PATH = $compilerBinDirectory + [IO.Path]::PathSeparator +
        $qtBinDirectory + [IO.Path]::PathSeparator + $originalPath
    try {
        & $deployToolPath "--$Configuration" '--compiler-runtime' '--no-translations' `
            '--dir' $stagingDirectory $applicationExecutable
        $deploySucceeded = $LASTEXITCODE -eq 0
    }
    finally {
        $env:PATH = $originalPath
    }
}

if (-not $deploySucceeded) {
    Write-Warning 'windeployqt failed or is unavailable; applying the minimal Qt 5 deployment fallback.'
    Remove-Item -LiteralPath $stagingDirectory -Recurse -Force
    New-Item -ItemType Directory -Force -Path $stagingDirectory | Out-Null
    Copy-Item -LiteralPath $applicationExecutable -Destination $stagingDirectory -Force

    $objdumpPath = Join-Path $compilerBinDirectory 'objdump.exe'
    $usesDebugQt = $false
    if (Test-Path -LiteralPath $objdumpPath) {
        $dependencyOutput = (& $objdumpPath -p $applicationExecutable) -join "`n"
        $usesDebugQt = $dependencyOutput -match 'DLL Name:\s+Qt5Cored\.dll'
    }
    function Get-QtDeploymentName([string]$FileName) {
        if ($usesDebugQt) {
            return $FileName -replace '\.dll$', 'd.dll'
        }
        return $FileName
    }

    $qtLibraries = @(
        'Qt5Core.dll', 'Qt5Gui.dll', 'Qt5Widgets.dll',
        'Qt5Network.dll', 'Qt5Multimedia.dll', 'Qt5Sql.dll'
    )
    foreach ($library in $qtLibraries) {
        $deploymentLibrary = Get-QtDeploymentName $library
        Copy-RequiredFile -Source (Join-Path $qtBinDirectory $deploymentLibrary) `
            -Destination $stagingDirectory
    }

    foreach ($library in $requiredCompilerRuntime) {
        $libraryPath = Join-Path $compilerBinDirectory $library
        Copy-RequiredFile -Source $libraryPath -Destination $stagingDirectory
    }

    $pluginMap = @{
        platforms      = @('qwindows.dll', 'qoffscreen.dll')
        sqldrivers     = @('qsqlite.dll')
        mediaservice   = @('dsengine.dll', 'qtmedia_audioengine.dll')
        audio          = @('qtaudio_windows.dll')
        playlistformats = @('qtmultimedia_m3u.dll')
        styles         = @('qwindowsvistastyle.dll')
        bearer         = @('qgenericbearer.dll')
    }
    foreach ($pluginFolder in $pluginMap.Keys) {
        $targetFolder = Join-Path $stagingDirectory $pluginFolder
        New-Item -ItemType Directory -Force -Path $targetFolder | Out-Null
        foreach ($pluginName in $pluginMap[$pluginFolder]) {
            $deploymentPlugin = Get-QtDeploymentName $pluginName
            $pluginPath = Join-Path (Join-Path $qtPluginDirectory $pluginFolder) $deploymentPlugin
            Copy-RequiredFile -Source $pluginPath -Destination $targetFolder
        }
    }
}

$requiredDeploymentAlternatives = @(
    @('MusicSystem.exe'),
    @('Qt5Core.dll', 'Qt5Cored.dll'),
    @('Qt5Widgets.dll', 'Qt5Widgetsd.dll'),
    @('platforms\qwindows.dll', 'platforms\qwindowsd.dll'),
    @('sqldrivers\qsqlite.dll', 'sqldrivers\qsqlited.dll'),
    @('mediaservice\dsengine.dll', 'mediaservice\dsengined.dll')
)
foreach ($alternatives in $requiredDeploymentAlternatives) {
    $found = $false
    foreach ($relativePath in $alternatives) {
        if (Test-Path -LiteralPath (Join-Path $stagingDirectory $relativePath) -PathType Leaf) {
            $found = $true
            break
        }
    }
    if (-not $found) {
        throw "Deployment validation failed; expected one of: $($alternatives -join ', ')"
    }
}

foreach ($documentName in @('README.md', 'THIRD_PARTY_NOTICES.md')) {
    $documentPath = Join-Path $repositoryRoot $documentName
    if (Test-Path -LiteralPath $documentPath -PathType Leaf) {
        Copy-Item -LiteralPath $documentPath -Destination $stagingDirectory -Force
    }
}
$developmentDocument = Join-Path $repositoryRoot 'docs\DEVELOPMENT.md'
if (Test-Path -LiteralPath $developmentDocument -PathType Leaf) {
    $deploymentDocsDirectory = Join-Path $stagingDirectory 'docs'
    New-Item -ItemType Directory -Force -Path $deploymentDocsDirectory | Out-Null
    Copy-Item -LiteralPath $developmentDocument -Destination $deploymentDocsDirectory -Force
}

if (Test-Path -LiteralPath $deployDirectory) {
    Remove-Item -LiteralPath $deployDirectory -Recurse -Force
}
Move-Item -LiteralPath $stagingDirectory -Destination $deployDirectory
Write-Host "Deployed: $deployDirectory"

$archivePath = Join-Path $distDirectory ($DeployFolder + '.zip')
if (Test-Path -LiteralPath $archivePath) {
    Remove-Item -LiteralPath $archivePath -Force
}
Compress-Archive -LiteralPath $deployDirectory -DestinationPath $archivePath -CompressionLevel Optimal
Write-Host "Packaged: $archivePath"
