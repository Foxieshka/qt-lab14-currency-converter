QT += widgets network

CONFIG += c++17 console
CONFIG -= app_bundle

TARGET = CurrencyConverter
TEMPLATE = app

SOURCES += \
    main.cpp \
    ratetable.cpp \
    ratecache.cpp \
    rateprovider.cpp \
    rateclient.cpp \
    mainwindow.cpp

HEADERS += \
    ratetable.h \
    ratecache.h \
    rateprovider.h \
    rateclient.h \
    mainwindow.h
