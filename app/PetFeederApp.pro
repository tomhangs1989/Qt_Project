# 智能宠物喂养与环境监测系统 —— Qt 桌面端
QT += core gui widgets network sql charts

TARGET = PetFeederApp
TEMPLATE = app

CONFIG += c++11

DEFINES += QT_DEPRECATED_WARNINGS

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    devicelink.cpp \
    databasemanager.cpp \
    petmodels.cpp \
    weatherservice.cpp \
    dashboardpage.cpp \
    petspage.cpp \
    feedingpage.cpp \
    environmentpage.cpp \
    logpage.cpp

HEADERS += \
    mainwindow.h \
    devicelink.h \
    databasemanager.h \
    petmodels.h \
    weatherservice.h \
    dashboardpage.h \
    petspage.h \
    feedingpage.h \
    environmentpage.h \
    logpage.h
