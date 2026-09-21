QT += core gui widgets multimedia sql testlib

TEMPLATE = app
TARGET = MusicSystemTests
CONFIG += c++11 testcase

INCLUDEPATH += ../Music

SOURCES += \
    tst_core.cpp \
    ../Music/artwork.cpp \
    ../Music/lrcpage.cpp \
    ../Music/music.cpp \
    ../Music/musiclist.cpp

HEADERS += \
    ../Music/artwork.h \
    ../Music/lrcpage.h \
    ../Music/music.h \
    ../Music/musiclist.h

FORMS += ../Music/lrcpage.ui
