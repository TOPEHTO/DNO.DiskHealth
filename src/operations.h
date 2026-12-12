// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QStringList>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
namespace dh {
inline bool operationSucceeded(const QByteArray &bytes,int code) {
    if(code<0 || (code&7))return false;
    auto doc=QJsonDocument::fromJson(bytes);if(!doc.isObject())return false;
    auto smart=doc.object().value("smartctl").toObject();
    QStringList lines;for(auto v:smart.value("output").toArray())lines<<v.toString();
    for(auto v:smart.value("messages").toArray())lines<<v.toObject().value("string").toString();
    QString output=lines.join(" ").toLower();
    // smartctl can return exit 0 for unsupported NVMe self-tests.
    for(const auto &term:QStringList{"not supported","does not support","unsupported","unavailable","not implemented"})if(output.contains(term))return false;
    return true;
}

inline QStringList operationArgs(const QString &operation,int value) {
        QStringList args={"--json=ov"};
        if(operation=="short" || operation=="long")args<<"-t"<<operation;
        else if(operation=="abort")args<<"-X";
        else if(operation=="smart" && (value==0||value==1))args<<"-s"<<(value?"on":"off");
        else if(operation=="apm" && value>=1 && value<=255)args<<"-s"<<(value==255?"apm,off":"apm,"+QString::number(value));
        else if(operation=="aam" && (value==0||(value>=128&&value<=254)))args<<"-s"<<(value==0?"aam,off":"aam,"+QString::number(value));
        else if(operation=="standby" && value>=0 && value<=255 && value!=254)args<<"-s"<<"standby,"+QString::number(value);
        else return {};
        return args;
}
}
