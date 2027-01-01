QT += core network
CONFIG += c++17 console
TEMPLATE = app
TARGET = apitest
SOURCES += main.cpp ../src/stockservice.cpp
HEADERS += ../src/stockservice.h
