QT += core gui widgets network sql

CONFIG += c++17
TARGET = StockBall2
TEMPLATE = app

DEFINES += QT_DEPRECATED_WARNINGS

SOURCES += \
    src/main.cpp \
    src/thememanager.cpp \
    src/stockdb.cpp \
    src/stockservice.cpp \
    src/sparkline.cpp \
    src/rangebar.cpp \
    src/orderbook.cpp \
    src/indexcard.cpp \
    src/linechart.cpp \
    src/klinechart.cpp \
    src/floatball.cpp \
    src/addholdingdialog.cpp \
    src/mainwindow.cpp

HEADERS += \
    src/thememanager.h \
    src/stockdb.h \
    src/stockservice.h \
    src/sparkline.h \
    src/rangebar.h \
    src/orderbook.h \
    src/indexcard.h \
    src/linechart.h \
    src/klinechart.h \
    src/floatball.h \
    src/addholdingdialog.h \
    src/mainwindow.h

RESOURCES += res/res.qrc
