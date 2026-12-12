// SPDX-License-Identifier: GPL-3.0-or-later
#include "operations.h"
#include "benchmark.h"
#include "usbdiagnostics.h"
#include "authorization.h"
#include <QCoreApplication>
#include <QtDBus>
#include <QProcess>
#include <QElapsedTimer>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QCryptographicHash>
#include <QRegularExpression>
#include <QUuid>
#include <QThread>
#include <unistd.h>
#include <sys/stat.h>

static QString readSmall(const QString &path) {
    QFile f(path); if (!f.open(QIODevice::ReadOnly)) return {};
    return QString::fromUtf8(f.read(8192)).trimmed();
}
struct Result { QByteArray out, err; int code=-1; QString error; };
static Result run(const QString &program, const QStringList &args, int timeout) {
    Result r; QProcess p;
    QProcessEnvironment env; env.insert("PATH","/usr/sbin:/usr/bin"); env.insert("LC_ALL","C");
    p.setProcessEnvironment(env); p.setProgram(program); p.setArguments(args);
    p.start(); if (!p.waitForStarted(3000)) { r.error="Cannot start system diagnostic tool"; return r; }
    QElapsedTimer t; t.start();
    while(p.state()!=QProcess::NotRunning) {
        p.waitForFinished(100);
        r.out += p.readAllStandardOutput(); r.err += p.readAllStandardError();
        if (r.out.size()+r.err.size()>2*1024*1024 || t.elapsed()>timeout) {
            r.error=t.elapsed()>timeout ? "Diagnostic command timed out" : "Diagnostic output too large";
            p.kill(); p.waitForFinished(2000); return r;
        }
    }
    r.out+=p.readAllStandardOutput(); r.err+=p.readAllStandardError();
    if(r.out.size()+r.err.size()>2*1024*1024) {r.error="Diagnostic output too large";return r;}
    if (p.exitStatus()!=QProcess::NormalExit) r.error="Diagnostic process crashed";
    r.code=p.exitCode(); return r;
}
struct Device { QString token,node,stamp,identity,label,type,sys,capacity,controlNode,serial; double usbMbps=0; QString usbVersion; bool usb=false,raid=false; };
class Service : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.dno.DiskHealth")
    QHash<QString,Device> devices;
    QString salt=QUuid::createUuid().toString();
    QHash<QString,qint64> lastCall;
    QString failure(const QString &e) { return QString::fromUtf8(QJsonDocument(QJsonObject{{"error",e}}).toJson(QJsonDocument::Compact)); }
    QString hash(const QString &s) { return QString::fromLatin1(QCryptographicHash::hash(s.toUtf8(),QCryptographicHash::Sha256).toHex()); }
    QString authorize(bool interactive, bool modify=false) {
        if (!calledFromDBus()) return "Authorization denied";
        QString caller=message().service();
        auto now=QDateTime::currentMSecsSinceEpoch();
        if (lastCall.value(caller,0)+500>now) QThread::msleep(ulong(qMin(qint64(500),lastCall.value(caller,0)+500-now)));
        if (lastCall.size()>64) lastCall.clear();
        lastCall[caller]=QDateTime::currentMSecsSinceEpoch();
        QStringList args={"--action-id",modify?"org.dno.DiskHealth.modify":"org.dno.DiskHealth.read","--system-bus-name",caller};
        if(interactive) args << "--allow-user-interaction";
        auto result=run(PKCHECK_PATH,args,90000);
        if(!result.error.isEmpty())return "Authorization service error";
        return dh::authorizationError(result.code,interactive);
    }
    QList<Device> enumerate() {
        QList<Device> out; QSet<QString> controllers;
        const QRegularExpression supported("^(sd[a-z]+|hd[a-z]+|nvme[0-9]+n[0-9]+)$");
        for (const auto &name : QDir("/sys/block").entryList(QDir::Dirs|QDir::NoDotAndDotDot)) {
            if (!supported.match(name).hasMatch()) continue;
            QString sys="/sys/block/"+name;
            QString canonical=QFileInfo(sys).canonicalFilePath();
            if (canonical.isEmpty() || canonical.contains("/virtual/")) continue;
            if (name.startsWith("nvme")) {
                QString controller=name.left(name.lastIndexOf('n')); // nvme0n1 -> nvme0
                if(controllers.contains(controller)) continue;
                controllers.insert(controller);
            }
            QString node="/dev/"+name;
            struct stat st {};
            if (::lstat(node.toLocal8Bit().constData(),&st)!=0 || !S_ISBLK(st.st_mode)) continue;
            QString identity=readSmall(sys+"/device/wwid")+"|"+readSmall(sys+"/wwid")+"|"+
                             readSmall(sys+"/device/serial")+"|"+canonical;
            QString stamp=canonical+"|"+readSmall(sys+"/dev")+"|"+readSmall(sys+"/diskseq")+"|"+identity;
            Device d; d.node=node; d.stamp=stamp; d.identity=hash(identity);
            d.token=hash(salt+stamp); d.label=readSmall(sys+"/device/model");
            d.sys=sys; d.usb=canonical.contains("/usb"); bool sizeValid=false;auto sectors=readSmall(sys+"/size").toULongLong(&sizeValid);if(sizeValid)d.capacity=QString::number(sectors*512ULL);
            if(d.usb){
                QString parent=canonical;
                while(parent.startsWith("/sys/devices/")){
                    bool ok=false;double speed=readSmall(parent+"/speed").toDouble(&ok);
                    if(ok){d.usbMbps=speed;d.usbVersion=readSmall(parent+"/version");break;}
                    parent=QFileInfo(parent).path();
                }
            }
            if(d.label.isEmpty()) d.label=name;
            out.append(d);
        }
        return out;
    }
    bool present(const Device &d) {
        struct stat st{};
        if(::lstat((d.controlNode.isEmpty()?d.node:d.controlNode).toLocal8Bit().constData(),&st)!=0 || (!S_ISBLK(st.st_mode)&&!S_ISCHR(st.st_mode)))return false;
        if(d.raid)return d.stamp==QString::number(qulonglong(st.st_rdev))+"|"+QString::number(qulonglong(st.st_ino));
        for(const auto &fresh:enumerate())if(fresh.node==d.node && fresh.stamp==d.stamp)return true;
        return false;
    }
    QStringList readArgs(const Device &d,bool noWake) {
        QStringList args={"--json=ov","-a"};
        if(noWake)args<<"-n"<<"standby,2";
        if(!d.type.isEmpty())args<<"-d"<<d.type;
        args<<d.node;return args;
    }
    QString readDevice(const QString &id,bool noWake) {
        auto expected=devices.value(id);
        if(!present(expected)) { devices.remove(id); return failure("Device disconnected or replaced; rescan required"); }
        auto result=run(SMARTCTL_PATH,readArgs(expected,noWake),20000);
        if(!present(expected)) { devices.remove(id); return failure("Device disconnected or replaced; rescan required"); }
        if(!result.error.isEmpty() && !expected.usb) return failure(result.error);
        QJsonParseError error; auto doc=QJsonDocument::fromJson(result.out,&error);
        if((error.error!=QJsonParseError::NoError || !doc.isObject()) && !expected.usb) return failure("smartctl returned invalid JSON");
        auto o=doc.object(); if(expected.usb)o=dh::usbBasic(o,expected.label,expected.capacity);
        auto status=o.value("smartctl").toObject();
        // A process timeout has no SMART exit flags. Never interpret -1 as
        // every device-failure bit being set.
        status["exit_status"]=result.code>=0?result.code:2; o["smartctl"]=status;
        // Identification from sysfs remains useful for flash media without SMART.
        o["dno_usb"]=expected.usb;
        if(o.value("model_name").toString().isEmpty() && o.value("product").toString().isEmpty())o["model_name"]=expected.label;
        if(!o.contains("user_capacity") && !expected.capacity.isEmpty())o["user_capacity"]=QJsonObject{{"bytes_s",expected.capacity}};
        if(expected.usb && o.value("device").toObject().value("protocol").toString().isEmpty())o["device"]=QJsonObject{{"protocol","USB"}};
        // For controller slots, do not merge history after a disk replacement.
        QString serial=o.value("serial_number").toString();devices[id].serial=serial;
        o["dno_identity"]=expected.raid?(serial.isEmpty()?QString():hash(expected.identity+"|"+serial)):expected.identity;
        return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
    }
public slots:
    QString Benchmark(const QString &id) {
        if(id.size()!=64 || !devices.contains(id))return failure("Unknown device; rescan required");
        if(auto e=authorize(true);!e.isEmpty())return failure(e);
        auto d=devices.value(id);
        if(d.raid)return failure("Speed test is unavailable for this RAID target");
        if(!present(d))return failure("Device disconnected or replaced; rescan required");
        auto result=run(QCoreApplication::applicationFilePath(),{"--benchmark-worker",d.node,d.stamp},20000);
        if(!result.error.isEmpty())return failure(result.error);
        if(!present(d))return failure("Device disconnected or replaced; rescan required");
        QJsonParseError err;auto doc=QJsonDocument::fromJson(result.out,&err);
        if(result.code!=0 || err.error!=QJsonParseError::NoError || !doc.isObject())return failure("Speed measurement failed");
        auto o=doc.object();if(o.contains("error"))return failure(o.value("error").toString());
        o["usb"]=d.usb;o["usb_mbps"]=d.usbMbps;o["usb_version"]=d.usbVersion;
        return QString::fromUtf8(QJsonDocument(QJsonObject{{"benchmark",o}}).toJson(QJsonDocument::Compact));
    }
    QString Discover(bool interactive) {
        if (auto e=authorize(interactive);!e.isEmpty())return failure(e);
        devices.clear(); QJsonArray a;
        auto inventory=enumerate();
        // Read-only discovery: never probe arbitrary client-provided paths or types.
        auto scan=run(SMARTCTL_PATH,{"--json=v","--scan"},20000);
        auto listed=QJsonDocument::fromJson(scan.out).object().value("devices").toArray();
        const QRegularExpression raidType("^(megaraid,[0-9]+|aacraid,[0-9]+,[0-9]+,[0-9]+|cciss,[0-9]+|areca,[0-9]+(/[0-9]+)?|3ware,[0-9]+|hpt,[0-9]+/[0-9]+(/[0-9]+)?)$");
        const QRegularExpression nodePattern("^/dev/(sd[a-z]+|sg[0-9]+|bus/[0-9]+|cciss/c[0-9]+d[0-9]+|twa[0-9]+|twe[0-9]+|tws[0-9]+|arcmsr[0-9]+)$");
        for(auto v:listed) {
            auto o=v.toObject();QString node=o.value("name").toString(),type=o.value("type").toString();
            if(!raidType.match(type).hasMatch())continue;
            if(!nodePattern.match(node).hasMatch())continue;
            QString control=node;
            if(node.startsWith("/dev/bus/") && type.startsWith("megaraid,")) {
                control=QFileInfo::exists("/dev/megaraid_sas_ioctl_node")?"/dev/megaraid_sas_ioctl_node":"/dev/megadev0";
            }
            struct stat st{};if(::lstat(control.toLocal8Bit().constData(),&st)!=0 || (!S_ISBLK(st.st_mode)&&!S_ISCHR(st.st_mode)))continue;
            Device d;d.node=node;d.controlNode=control;d.type=type;d.raid=true;d.label="RAID · "+type;
            d.stamp=QString::number(qulonglong(st.st_rdev))+"|"+QString::number(qulonglong(st.st_ino));
            d.identity=hash(node+"|"+type);d.token=hash(salt+d.identity+d.stamp);inventory.append(d);
        }
        for (const auto &d : inventory) {
            devices[d.token]=d;
            a.append(QJsonObject{{"id",d.token},{"node",d.node},{"label",d.label},{"identity",d.identity},{"usb",d.usb},{"raid",d.raid}});
        }
        return QString::fromUtf8(QJsonDocument(QJsonObject{{"devices",a}}).toJson(QJsonDocument::Compact));
    }
    QString Read(const QString &id, bool noWake, bool interactive) {
        if(id.size()!=64 || !devices.contains(id)) return failure("Unknown device; rescan required");
        if (auto e=authorize(interactive);!e.isEmpty())return failure(e);
        return readDevice(id,noWake);
    }

    QString Operate(const QString &id,const QString &operation,int value) {
        if(id.size()!=64 || !devices.contains(id))return failure("Unknown device; rescan required");
        QStringList args=dh::operationArgs(operation,value);
        if(args.isEmpty())return failure("Invalid operation or value");
        if (auto e=authorize(true,true);!e.isEmpty())return failure(e);
        auto d=devices.value(id);if(!present(d))return failure("Device disconnected or replaced; rescan required");
        if(d.raid || operation=="apm" || operation=="aam" || operation=="standby") {
            QStringList identify={"--json=v","-i"};if(!d.type.isEmpty())identify<<"-d"<<d.type;identify<<d.node;
            auto probe=run(SMARTCTL_PATH,identify,20000);
            if(!probe.error.isEmpty())return failure(probe.error);
            auto identity=QJsonDocument::fromJson(probe.out).object();
            if(d.raid && (d.serial.isEmpty() || identity.value("serial_number").toString()!=d.serial))return failure("Device identity cannot be verified; read diagnostics again");
            if((operation=="apm" || operation=="aam" || operation=="standby") && identity.value("device").toObject().value("protocol").toString()!="ATA")return failure("Operation failed or is not supported by this device");
        }
        if(!d.type.isEmpty())args<<"-d"<<d.type;
        args<<d.node;
        auto result=run(SMARTCTL_PATH,args,20000);
        if(!result.error.isEmpty())return failure(result.error);
        if(!dh::operationSucceeded(result.out,result.code))return failure("Operation failed or is not supported by this device");
        return QString::fromUtf8(QJsonDocument(QJsonObject{{"operation",operation},{"message","Operation completed; refresh to see device status"},{"reading",QJsonDocument::fromJson(readDevice(id,true).toUtf8()).object()}}).toJson(QJsonDocument::Compact));
    }

};
int main(int argc,char **argv) {
    QCoreApplication app(argc,argv);
    if(geteuid()!=0) { qCritical("Service requires system D-Bus activation as root"); return 1; }
    if(app.arguments().size()==4 && app.arguments()[1]=="--benchmark-worker")return dh::benchmarkWorker(app.arguments()[2],app.arguments()[3]);
    auto bus=QDBusConnection::systemBus(); Service service;
    if(!bus.registerObject("/org/dno/DiskHealth",&service,QDBusConnection::ExportAllSlots) ||
       !bus.registerService("org.dno.DiskHealth")) { qCritical() << bus.lastError(); return 1; }
    return app.exec();
}
#include "service.moc"

