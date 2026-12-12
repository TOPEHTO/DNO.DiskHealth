// SPDX-License-Identifier: GPL-3.0-or-later
#include "backend.h"
#include <QtDBus>
#include <QJsonDocument>
#include <QTimer>
#include <QFile>
#include <QCoreApplication>
Backend::Backend(bool demo,QObject *parent):QObject(parent),demoMode(demo) {}
void Backend::call(const QString &method,const QVariantList &args,bool scanning) {
    auto msg=QDBusMessage::createMethodCall("org.dno.DiskHealth","/org/dno/DiskHealth","org.dno.DiskHealth",method);
    msg.setArguments(args);
    auto *w=new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(msg,180000),this);
    connect(w,&QDBusPendingCallWatcher::finished,this,[this,scanning,w] {
        QDBusPendingReply<QString> reply=*w; w->deleteLater();
        if(reply.isError()) { emit failed(reply.error().message()); return; }
        QByteArray bytes=reply.value().toUtf8();
        QJsonParseError err; auto doc=QJsonDocument::fromJson(bytes,&err);
        if(err.error!=QJsonParseError::NoError || !doc.isObject()) { emit failed("Invalid service response"); return; }
        auto o=doc.object();
        if(o.contains("error")) { emit failed(o.value("error").toString()); return; }
        if(o.contains("benchmark")){emit benchmarkReady(o.value("benchmark").toObject());return;}
        if(o.contains("operation")){emit operated(o.value("message").toString(),o.contains("reading")?QJsonDocument(o.value("reading").toObject()).toJson():QByteArray());return;}
        if(scanning) emit discovered(o.value("devices").toArray()); else emit received(bytes);
    });
}
void Backend::discover(bool interactive) {
    if(!demoMode) { call("Discover",{interactive},true); return; }
    QTimer::singleShot(100,this,[this] {
        emit discovered(QJsonArray{
            QJsonObject{{"id","ata"},{"node","DEMO"},{"label","SATA HDD"},{"identity","demo-ata"}},
            QJsonObject{{"id","nvme"},{"node","DEMO"},{"label","NVMe SSD"},{"identity","demo-nvme"}},
            QJsonObject{{"id","bad"},{"node","DEMO"},{"label","HDD ⚠"},{"identity","demo-bad"}},
            QJsonObject{{"id","usb"},{"node","DEMO"},{"label","USB"},{"identity","demo-usb"}},
            QJsonObject{{"id","scsi"},{"node","DEMO"},{"label","SAS"},{"identity","demo-scsi"}}});
    });
}
void Backend::read(const QString &id,bool noWake,bool interactive) {
    emit readRequested(id,interactive);
    if(!demoMode) { call("Read",{id,noWake,interactive},false); return; }
    QTimer::singleShot(100,this,[this,id] {
        QString name=id=="usb" ? "usb-no-smart.json" : id=="scsi" ? "scsi.json" : id=="bad" ? "ata-warning.json" : id=="nvme" ? "nvme.json" : "ata.json";
        QStringList paths={QString(DATA_DIR)+"/fixtures/"+name,
            QCoreApplication::applicationDirPath()+"/../fixtures/"+name};
        const QString demoDir=qEnvironmentVariable("DNO_DISKHEALTH_DEMO_DIR");
        if(!demoDir.isEmpty())paths=QStringList{demoDir+"/"+name};
        for(const auto &path:paths) { QFile f(path); if(f.open(QIODevice::ReadOnly)) { emit received(f.readAll()); return; } }
        emit failed("Demo fixtures not found");
    });
}


void Backend::operate(const QString &id,const QString &operation,int value) {
    if(demoMode){QTimer::singleShot(100,this,[this]{emit operated("Operation completed; refresh to see device status",{});});return;}
    call("Operate",{id,operation,value},false);
}

void Backend::benchmark(const QString &id) {
    if(!demoMode){call("Benchmark",{id},false);return;}
    QTimer::singleShot(300,this,[this,id]{emit benchmarkReady(QJsonObject{{"bytes","300000000"},{"seconds",12.0},{"read_mb_s",25.0},{"direct_io",true},{"usb",id=="usb"},{"usb_mbps",id=="usb"?480:0},{"demo",true}});});
}
