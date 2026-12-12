// SPDX-License-Identifier: GPL-3.0-or-later
#include <QtTest>
#include <QJsonDocument>
#include <QJsonArray>
#include <QTemporaryDir>
#include <QSqlQuery>
#include "health.h"
#include "presentation.h"
#include "benchmark.h"
#include "usbdiagnostics.h"
#include "history.h"
#include "localization.h"
#include "operations.h"
#include "authorization.h"
class Tests:public QObject {
    Q_OBJECT
    QJsonObject fixture(const char *name) {
        QFile f(QString(FIXTURE_DIR)+"/"+name); if(!f.open(QIODevice::ReadOnly))qFatal("Fixture missing");
        return QJsonDocument::fromJson(f.readAll()).object();
    }
    dh::Reading parse(const QJsonObject &o){return dh::parse(QJsonDocument(o).toJson());}
private slots:
    void healthyAta(){auto r=parse(fixture("ata.json"));QCOMPARE(r.state,dh::State::Good);QCOMPARE(r.temperature,34);QCOMPARE(r.attributes.size(),4);}
    void sectors(){auto r=parse(fixture("ata-warning.json"));QCOMPARE(r.state,dh::State::Caution);QVERIFY(r.reasons.join(" ").contains("sector"));QCOMPARE(r.attributes.size(),4);}
    void nvme(){auto r=parse(fixture("nvme.json"));QCOMPARE(r.state,dh::State::Good);QCOMPARE(r.hours,QString("980"));QCOMPARE(r.used,QString("7"));}
    void nvmeFailure(){
        auto o=fixture("nvme.json");auto nv=o["nvme_smart_health_information_log"].toObject();
        nv["critical_warning"]=8;o["nvme_smart_health_information_log"]=nv;
        QCOMPARE(parse(o).state,dh::State::Bad);
    }
    void nvmeWear(){
        auto o=fixture("nvme.json");auto nv=o["nvme_smart_health_information_log"].toObject();
        nv["percentage_used"]=123;nv["media_errors"]=1;o["nvme_smart_health_information_log"]=nv;
        auto r=parse(o);QCOMPARE(r.state,dh::State::Caution);QCOMPARE(r.used,QString("123"));
    }
    void missing(){QCOMPARE(parse(QJsonObject{{"json_format_version",QJsonArray{1,0}}}).state,dh::State::Unknown);}
    void malformed(){QVERIFY(!dh::parse("{").valid);}
    void futureFormat(){QVERIFY(!parse(QJsonObject{{"json_format_version",QJsonArray{2,0}}}).valid);}
    void partial(){
        auto o=fixture("ata.json");o["smartctl"]=QJsonObject{{"exit_status",4}};
        auto r=parse(o);QVERIFY(r.valid);QVERIFY(r.partial);QCOMPARE(r.state,dh::State::Unknown);QCOMPARE(r.temperature,34);
    }
    void failureBit(){
        auto o=fixture("ata.json");o["smartctl"]=QJsonObject{{"exit_status",8}};
        QCOMPARE(parse(o).state,dh::State::Bad);
    }
    void normalizedThreshold(){
        auto o=fixture("ata.json");auto attrs=o["ata_smart_attributes"].toObject();auto rows=attrs["table"].toArray();auto a=rows[0].toObject();
        a["flags"]=QJsonObject{{"prefailure",true}};a["value"]=10;a["thresh"]=10;rows[0]=a;attrs["table"]=rows;o["ata_smart_attributes"]=attrs;
        QCOMPARE(parse(o).state,dh::State::Bad);
    }
    void standby(){auto r=parse(QJsonObject{{"json_format_version",QJsonArray{1,0}},{"smartctl",QJsonObject{{"exit_status",2}}}});QCOMPARE(r.state,dh::State::Unknown);QVERIFY(r.partial);}
    void largeInteger(){
        auto o=QJsonDocument::fromJson("{\"n\":9007199254740993}").object();
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        QCOMPARE(dh::exact(o,"n"),QString("9007199254740993"));
#else
        QVERIFY(dh::exact(o,"n").isEmpty()); // Reject a rounded value without _s.
#endif
        o=QJsonObject{{"n_s","18446744073709551618"}};QCOMPARE(dh::exact(o,"n"),QString("18446744073709551618"));
    }
    void unknownSsd(){
        auto o=fixture("ata-warning.json");o["rotation_rate"]=0;o["smartctl"]=QJsonObject{{"exit_status",0}};o["temperature"]=QJsonObject{{"current",30}};
        QCOMPARE(parse(o).state,dh::State::Good); // HDD raw-sector heuristics not applied to SSD
    }
    void exportPrivacy(){
        auto o=fixture("nvme.json");o["wwn"]=QJsonObject{{"id","SECRET-WWN"}};o["vendor_secret"]="PRIVATE";
        auto output=QJsonDocument(dh::redacted(parse(o))).toJson();
        QVERIFY(!output.contains("DEMO-NVME-SERIAL"));QVERIFY(!output.contains("SECRET-WWN"));QVERIFY(!output.contains("PRIVATE"));
        QVERIFY(output.contains("18446744073709551618"));
    }
    void usbWithoutSmart(){auto r=parse(fixture("usb-no-smart.json"));QVERIFY(r.valid);QVERIFY(r.unsupported);QCOMPARE(r.state,dh::State::Unknown);QVERIFY(!r.model.isEmpty());QCOMPARE(r.capacity,QString("32000000000"));}
    void unknownBridge(){auto o=fixture("usb-no-smart.json");o.remove("smart_support");o["smartctl"]=QJsonObject{{"exit_status",1},{"messages",QJsonArray{QJsonObject{{"string","Unknown USB bridge [0x1234:0x5678]"}}}}};auto r=parse(o);QVERIFY(!r.unsupported);QCOMPARE(r.state,dh::State::Unknown);QVERIFY(r.reasons.join(" ").contains("bridge"));}
    void scsiErrors(){auto o=fixture("scsi.json");QCOMPARE(parse(o).state,dh::State::Good);o["scsi_grown_defect_list"]=2;QCOMPARE(parse(o).state,dh::State::Caution);QVERIFY(parse(o).attributes.size()>=4);}
    void russian(){QCOMPARE(dh::attributeName("percentage_used",true),QString::fromUtf8("Использованный ресурс, %"));for(const auto &reason:parse(fixture("ata-warning.json")).reasons){QString translated=dh::localized(reason,true);QVERIFY2(translated!=reason,qPrintable(reason));QVERIFY(!translated.startsWith(QString::fromUtf8("Системное сообщение")));}}
    void selfTestSchemas(){auto o=fixture("scsi.json");QCOMPARE(parse(o).lastSelfTest,QString("Self-test completed without errors"));o["scsi_self_test_status"]=QJsonObject{{"in_progress",true},{"completion_percent",42}};QVERIFY(parse(o).selfTest.contains("Completed: 42 %"));auto n=fixture("nvme.json");n["nvme_self_test_log"]=QJsonObject{{"current_self_test_operation",QJsonObject{{"value",1}}},{"current_self_test_completion_percent",19}};QVERIFY(parse(n).selfTest.contains("Completed: 19 %"));}
    void nvmeSelfTestFailure(){auto o=fixture("nvme.json");o["nvme_self_test_log"]=QJsonObject{{"table",QJsonArray{QJsonObject{{"self_test_result",QJsonObject{{"value",7}}}}}}};QCOMPARE(parse(o).state,dh::State::Caution);QVERIFY(parse(o).lastSelfTest.contains("failed"));}
    void unsupportedOperationExitZero(){QJsonObject o{{"smartctl",QJsonObject{{"output",QJsonArray{"Self-tests not supported"}}}}};QVERIFY(!dh::operationSucceeded(QJsonDocument(o).toJson(),0));QVERIFY(!dh::operationSucceeded("invalid",0));o["smartctl"]=QJsonObject{{"output",QJsonArray{"Self-test has begun"}}};QVERIFY(dh::operationSucceeded(QJsonDocument(o).toJson(),0));QVERIFY(!dh::operationSucceeded(QJsonDocument(o).toJson(),4));}
    void operationAllowlist(){QCOMPARE(dh::operationArgs("short",0),QStringList({"--json=ov","-t","short"}));QVERIFY(dh::operationArgs("erase",0).isEmpty());QVERIFY(dh::operationArgs("apm",0).isEmpty());QVERIFY(dh::operationArgs("aam",127).isEmpty());QVERIFY(dh::operationArgs("standby",254).isEmpty());QVERIFY(dh::operationArgs("smart",2).isEmpty());QVERIFY(dh::operationArgs("apm",256).isEmpty());QVERIFY(dh::operationArgs("short; rm",0).isEmpty());QCOMPARE(dh::operationArgs("apm",255).last(),QString("apm,off"));}
    void capacityDisplay(){QCOMPARE(dh::formatCapacity("1000204886016",true),QString::fromUtf8("1,00 ТБ"));QCOMPARE(dh::formatCapacity("2000398934016",true),QString::fromUtf8("2,00 ТБ"));QCOMPARE(dh::formatCapacity("512000000000",true),QString::fromUtf8("512,00 ГБ"));QCOMPARE(dh::formatCapacity("32000000000",false),QString("32.00 GB"));QCOMPARE(dh::formatCapacity("",true),QString::fromUtf8("—"));}
    void runningVersusPreviousTest(){auto o=fixture("nvme.json");auto r=parse(o);QVERIFY(r.selfTestRunning);QVERIFY(r.selfTest.contains("Completed: 50 %"));QVERIFY(!r.selfTest.contains("without errors"));QCOMPARE(r.lastSelfTest,QString("Self-test completed without errors"));auto text=dh::selfTestText(r,true);QVERIFY(text.contains(QString::fromUtf8("не результат текущего теста")));auto log=o["nvme_self_test_log"].toObject();log["current_self_test_operation"]=QJsonObject{{"value",0}};o["nvme_self_test_log"]=log;r=parse(o);QVERIFY(!r.selfTestRunning);QVERIFY(!r.selfTest.contains("50"));}
    void authorizationResults(){QVERIFY(dh::authorizationError(0,false).isEmpty());QCOMPARE(dh::authorizationError(2,false),QString("Authorization required"));QCOMPARE(dh::authorizationError(2,true),QString("Authentication agent unavailable"));QCOMPARE(dh::authorizationError(3,true),QString("Authentication cancelled"));QCOMPARE(dh::authorizationError(127,true),QString("Authorization service error"));QCOMPARE(dh::authorizationError(1,true),QString("Authorization denied"));}
    void humanUnits(){
        QCOMPARE(dh::multiplyDecimal("18446744073709551618",512000),QString("9444732965739290428416000"));
        QCOMPARE(dh::informationSize("512000",true),QString::fromUtf8("512,00 КБ"));
        QCOMPARE(dh::informationSize("1000000000",true),QString::fromUtf8("1,00 ГБ"));
        QCOMPARE(dh::informationSize("2000000000000",true),QString::fromUtf8("2,00 ТБ"));
        auto r=parse(fixture("nvme.json"));r.attributes={{"","data_units_written","","","","1000000"},{"","vendor_unknown","","","","123"},{"","host_reads","","","","7"}};
        bool bytes=false,requests=false;for(const auto &m:dh::metrics(r,true)){QVERIFY(!m.name.contains("vendor"));QVERIFY(!m.help.isEmpty());if(m.name.contains(QString::fromUtf8("Всего записано"))){QCOMPARE(m.value,QString::fromUtf8("512,00 ГБ"));bytes=true;}if(m.name.contains(QString::fromUtf8("запросов"))){QVERIFY(!m.value.contains(QString::fromUtf8("ГБ")));requests=true;}}QVERIFY(bytes);QVERIFY(requests);
    }
    void usbBasicFailure(){
        auto o=dh::usbBasic({},"Flash","32000000000");auto r=parse(o);QVERIFY(r.valid);QCOMPARE(r.state,dh::State::Unknown);QVERIFY(!r.unsupported);QCOMPARE(r.capacity,QString("32000000000"));QVERIFY(r.reasons.join(" ").contains("USB diagnostics unavailable"));
        o=fixture("usb-no-smart.json");o["smartctl"]=QJsonObject{{"exit_status",4}};r=parse(dh::usbBasic(o,"Flash","32000000000"));QVERIFY(r.unsupported);QVERIFY(!r.reasons.join(" ").contains("commands failed"));
        o["smart_status"]=QJsonObject{{"passed",false}};o=dh::usbBasic(o,"Flash","32000000000");QVERIFY(!o.value("dno_basic_only").toBool());QCOMPARE(parse(o).state,dh::State::Bad);
        o=QJsonObject{{"smartctl",QJsonObject{{"exit_status",8}}}};QVERIFY(!dh::usbBasic(o,"Flash","1").value("dno_basic_only").toBool());
    }
    void speedAssessment(){
        QJsonObject r{{"usb",true},{"usb_mbps",5000},{"read_mb_s",25.0},{"seconds",12.0},{"bytes","300000000"}};
        auto text=dh::speedConclusion(r,true);QVERIFY(text.contains(QString::fromUtf8("USB 5 Гбит/с")));QVERIFY(text.contains(QString::fromUtf8("сам накопитель читает медленнее")));
        r["read_mb_s"]=150;text=dh::speedConclusion(r,true);QVERIFY(text.contains(QString::fromUtf8("выше теоретического предела")));
        r["usb_mbps"]=480;r["read_mb_s"]=30;text=dh::speedConclusion(r,true);QVERIFY(text.contains("USB 2.0"));QVERIFY(text.contains(QString::fromUtf8("не доказывает")));
        r["read_mb_s"]=200;QVERIFY(dh::speedConclusion(r,true).contains(QString::fromUtf8("противоречиво")));
        r["usb_mbps"]=0;QVERIFY(dh::speedConclusion(r,true).contains(QString::fromUtf8("нельзя надёжно определить")));
        r["usb"]=false;QVERIFY(dh::speedConclusion(r,true).contains(QString::fromUtf8("не USB-подключение")));
        r["seconds"]=0.2;QVERIFY(dh::speedConclusion(r,true).contains(QString::fromUtf8("коротким")));
        r["usb"]=true;r["usb_mbps"]=10000;QVERIFY(dh::speedConclusion(r,true).contains(QString::fromUtf8("10,00 Гбит/с")));
        r["usb_mbps"]=12;r["read_mb_s"]=0.8;QVERIFY(dh::speedConclusion(r,true).contains("Full-Speed"));
    }
    void history(){
        QTemporaryDir dir;QString path=dir.path()+"/history.sqlite";auto r=parse(fixture("ata.json"));
        {dh::History h(path);QVERIFY(h.error.isEmpty());QVERIFY(h.add("a",r));QCOMPARE(h.temperatures("a").size(),1);QVERIFY(h.temperatures("b").isEmpty());}
        {dh::History h(path);QCOMPARE(h.temperatures("a").size(),1);}
    }
    void futureHistory(){
        QTemporaryDir dir; QString path=dir.path()+"/future.sqlite";
        {auto db=QSqlDatabase::addDatabase("QSQLITE","future");db.setDatabaseName(path);QVERIFY(db.open());QSqlQuery q(db);QVERIFY(q.exec("PRAGMA user_version=42"));}
        QSqlDatabase::removeDatabase("future");
        dh::History h(path);QVERIFY(!h.error.isEmpty());QVERIFY(!h.add("a",parse(fixture("ata.json"))));
    }
};
QTEST_GUILESS_MAIN(Tests)
#include "test_health.moc"

