#include "musicwindow.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDebug>
#include <QFile>
#include <QFont>
#include <QMessageBox>
#include <QSharedMemory>
#include <QStandardPaths>
#include <QTimer>
#include <QTextStream>
#include <QUrl>

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QFont applicationFont(QStringLiteral("Microsoft YaHei UI"));
    applicationFont.setPixelSize(13);
    application.setFont(applicationFont);
    QCoreApplication::setOrganizationName("MusicSystem");
    QCoreApplication::setApplicationName("MusicSystem");
    QCoreApplication::setApplicationVersion("1.0.0");

    const QStringList arguments = application.arguments();
    const bool smokeTest = arguments.contains("--smoke-test");
    const int playbackSmokeArgument = arguments.indexOf("--playback-smoke");
    const QString playbackSmokePath = playbackSmokeArgument >= 0
        && playbackSmokeArgument + 1 < arguments.size()
        ? arguments.at(playbackSmokeArgument + 1)
        : QString();
    const bool playbackSmokeTest = !playbackSmokePath.isEmpty();
    const int playbackReportArgument = arguments.indexOf("--playback-report");
    const QString playbackReportPath = playbackReportArgument >= 0
        && playbackReportArgument + 1 < arguments.size()
        ? arguments.at(playbackReportArgument + 1)
        : QString();
    const int screenshotArgument = arguments.indexOf("--screenshot");
    const QString screenshotPath = screenshotArgument >= 0
        && screenshotArgument + 1 < arguments.size()
        ? arguments.at(screenshotArgument + 1)
        : QString();
    const bool testRun = smokeTest || playbackSmokeTest
        || !screenshotPath.isEmpty();
    if (testRun) {
        QStandardPaths::setTestModeEnabled(true);
    }

    const QString instanceKey = testRun
        ? QString("MusicSystem.Smoke.%1").arg(QCoreApplication::applicationPid())
        : QStringLiteral("MusicSystem.SingleInstance");
    QSharedMemory singleInstance(instanceKey);
    if (!singleInstance.create(1)
        && singleInstance.error() == QSharedMemory::AlreadyExists) {
        QMessageBox::information(nullptr, "MusicSystem", "MusicSystem 已经在运行。");
        return 0;
    }

    MusicWindow window;
    if (testRun && !window.isReady()) {
        return 2;
    }
    window.show();

    const bool playbackStarted = !playbackSmokeTest
        || window.startPlaybackSmokeTest(QUrl::fromLocalFile(playbackSmokePath));

    bool screenshotSaved = screenshotPath.isEmpty();
    if (!screenshotPath.isEmpty()) {
        QTimer::singleShot(750, &window, [&window, screenshotPath, &screenshotSaved]() {
            screenshotSaved = window.grab().save(screenshotPath);
        });
    }

    // 供 CI/命令行验证完整初始化路径，不影响正常启动。
    if (testRun) {
        const int timeout = playbackSmokeTest ? 10000 : 1500;
        QTimer::singleShot(timeout, &application,
                          [&application, &window, &screenshotSaved,
                           playbackSmokeTest, playbackStarted,
                           playbackReportPath]() {
            const bool playbackPassed = !playbackSmokeTest
                || (playbackStarted && window.playbackSmokeTestPassed());
            if (playbackSmokeTest) {
                const QString report = window.playbackSmokeTestReport();
                qWarning().noquote()
                    << "Playback smoke test:"
                    << (playbackPassed ? "PASS" : "FAIL")
                    << report;
                if (!playbackReportPath.isEmpty()) {
                    QFile reportFile(playbackReportPath);
                    if (reportFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
                        QTextStream stream(&reportFile);
                        stream.setCodec("UTF-8");
                        stream << (playbackPassed ? "PASS " : "FAIL ")
                               << report << '\n';
                    }
                }
            }
            application.exit(screenshotSaved && playbackPassed ? 0 : 3);
        });
    }

    return application.exec();
}
