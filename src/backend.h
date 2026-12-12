// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QJsonArray>
#include <QJsonObject>
class Backend : public QObject {
    Q_OBJECT
public:
    explicit Backend(bool demo, QObject *parent=nullptr);
    void discover(bool interactive);
    void benchmark(const QString &id);
    void read(const QString &id,bool noWake,bool interactive);
    void operate(const QString &id,const QString &operation,int value);
signals:
    void benchmarkReady(const QJsonObject &result);
    void operated(const QString &message,const QByteArray &reading);
    void readRequested(const QString &id,bool interactive);
    void discovered(const QJsonArray &devices);
    void received(const QByteArray &bytes);
    void failed(const QString &error);
private:
    bool demoMode;
    void call(const QString &method, const QVariantList &args, bool scanning);
};

