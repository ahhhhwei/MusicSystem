QT += core gui widgets multimedia sql

TEMPLATE = app
TARGET = MusicSystem
VERSION = 1.0.0
QMAKE_TARGET_PRODUCT = MusicSystem
QMAKE_TARGET_DESCRIPTION = A focused local music player

CONFIG += c++11
DEFINES += QT_DEPRECATED_WARNINGS

SOURCES += \
    artwork.cpp \
    navigationitem.cpp \
    commonpage.cpp \
    trackrow.cpp \
    lrcpage.cpp \
    main.cpp \
    music.cpp \
    musiclist.cpp \
    musicslider.cpp \
    musicwindow.cpp \
    volumetool.cpp

HEADERS += \
    artwork.h \
    navigationitem.h \
    commonpage.h \
    trackrow.h \
    lrcpage.h \
    music.h \
    musiclist.h \
    musicslider.h \
    musicwindow.h \
    volumetool.h

FORMS += \
    navigationitem.ui \
    commonpage.ui \
    trackrow.ui \
    lrcpage.ui \
    musicslider.ui \
    musicwindow.ui \
    volumetool.ui

qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
