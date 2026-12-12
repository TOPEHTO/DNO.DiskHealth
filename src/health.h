// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QJsonObject>
#include <QStringList>
#include <QVector>
namespace dh {
enum class State { Good, Caution, Bad, Unknown };
struct Attribute {
    QString id, name, current, worst, threshold, raw;
};
struct Reading {
    QJsonObject original;
    QString model, serial, firmware, protocol, capacity, hours, cycles, used, spare;
    QVector<Attribute> attributes;
    State state = State::Unknown;
    QStringList reasons; // stable English diagnostic messages, never inferred values
    int temperature = -1;
    int exitStatus = 0;
    bool valid = false;
    bool partial = false;
    bool unsupported = false;
    bool sleeping = false;
    QString selfTest, lastSelfTest;
    bool selfTestRunning = false;
};
QString exact(const QJsonObject &obj, const QString &key);
Reading parse(const QByteArray &json, int temperatureWarning = 55);
QJsonObject redacted(const Reading &reading);
QString stateText(State state, bool russian);
}

