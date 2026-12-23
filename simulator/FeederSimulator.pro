# 智能喂食器设备模拟器（独立控制台程序，TCP 客户端）
QT += core network
QT -= gui

CONFIG += console c++11
CONFIG -= app_bundle

TARGET = FeederSimulator
TEMPLATE = app

SOURCES += main.cpp
