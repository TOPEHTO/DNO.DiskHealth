// SPDX-License-Identifier: GPL-3.0-or-later
#include "health.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonParseError>
#include <cmath>
namespace dh {
QString exact(const QJsonObject &o, const QString &key) {
    if (o.value(key + "_s").isString()) return o.value(key + "_s").toString();
    auto v = o.value(key);
    if (v.isString()) return v.toString();
    if (v.isDouble()) {
        // Qt 5 stores JSON numbers as doubles; smartctl --json=v supplies _s
        // companions for unsafe integers. Never display a rounded counter.
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        // Qt 6 retains integral JSON numbers as signed 64-bit values.
        auto n = v.toInteger();
        if (v.toDouble() == static_cast<double>(n)) return QString::number(n);
#endif
        if (std::abs(v.toDouble()) <= 9007199254740991.0)
            return QString::number(v.toDouble(), 'g', 16);
    }
    return {};
}
static bool positive(const QString &s) {
    for (auto c : s) if (c >= '1' && c <= '9') return true;
    return false;
}
Reading parse(const QByteArray &bytes, int tempWarning) {
    Reading r;
    QJsonParseError err;
    auto doc = QJsonDocument::fromJson(bytes, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        r.reasons << "Invalid JSON diagnostic response"; return r;
    }
    r.original = doc.object();
    auto o = r.original;
    auto version = o.value("json_format_version").toArray();
    if (version.isEmpty() || version[0].toInt() != 1) {
        r.reasons << "Unsupported smartctl JSON format"; return r;
    }
    r.valid = true;
    auto s = o.value("smartctl").toObject();
    r.exitStatus = s.value("exit_status").toInt();
    r.model = o.value("model_name").toString();
    if (r.model.isEmpty()) r.model = o.value("product").toString();
    r.serial = o.value("serial_number").toString();
    r.firmware = o.value("firmware_version").toString();
    r.protocol = o.value("device").toObject().value("protocol").toString();
    r.capacity = exact(o.value("user_capacity").toObject(), "bytes");
    r.hours = exact(o.value("power_on_time").toObject(), "hours");
    r.cycles = exact(o, "power_cycle_count");
    auto temp = o.value("temperature").toObject().value("current");
    if (temp.isDouble() && temp.toInt() >= 0 && temp.toInt() <= 200) r.temperature = temp.toInt();
    auto smart = o.value("smart_status").toObject();
    bool known = smart.value("passed").isBool();
    bool bad = known && !smart.value("passed").toBool();
    bool caution = false;
    if (bad) r.reasons << "Device reports SMART failure";
    r.partial = (r.exitStatus & 7) != 0;
    auto support=o.value("smart_support").toObject();
    r.unsupported=support.value("available").isBool() && !support.value("available").toBool();
    QStringList toolMessages;
    for(auto m:s.value("messages").toArray())toolMessages<<m.toObject().value("string").toString();
    for(auto line:s.value("output").toArray())toolMessages<<line.toString();
    QString diagnostic=toolMessages.join(" ");
    bool basic=o.value("dno_basic_only").toBool();
    bool unknownBridge=diagnostic.contains("Unknown USB bridge",Qt::CaseInsensitive) || diagnostic.contains("Unsupported USB bridge",Qt::CaseInsensitive);
    r.sleeping=diagnostic.contains("STANDBY",Qt::CaseInsensitive) && (r.exitStatus&2);
    if(r.unsupported)r.reasons<<"SMART is not supported by this device";
    else if(unknownBridge)r.reasons<<"USB bridge is not recognized; SMART availability is unknown";
    else if(r.sleeping)r.reasons<<"Device is sleeping; reading skipped";
    else if(support.value("enabled").isBool() && !support.value("enabled").toBool())r.reasons<<"SMART is disabled on this device";

    if (!basic && (r.exitStatus & 1)) r.reasons << "smartctl command or internal error";
    if ((r.exitStatus & 2) && !unknownBridge && !r.sleeping && !r.unsupported && !basic) r.reasons << "Device unavailable, identification failed, or drive sleeping";
    if (!basic && (r.exitStatus & 4)) r.reasons << "Some diagnostic commands failed; data is incomplete";
    if (r.exitStatus & 8) { bad = true; r.reasons << "SMART failure reported in exit status"; }
    if (r.exitStatus & 16) { bad = true; r.reasons << "Prefail attribute has reached its threshold"; }
    if (r.exitStatus & 32) { caution = true; r.reasons << "An attribute crossed its threshold in the past"; }
    if (r.exitStatus & 64) { caution = true; r.reasons << "Device error log contains historical entries"; }
    if (r.exitStatus & 128) { caution = true; r.reasons << "Self-test log contains failures"; }
    auto ata = o.value("ata_smart_attributes").toObject().value("table").toArray();
    for (auto av : ata) {
        auto a = av.toObject(); auto raw = a.value("raw").toObject();
        QString rawText = exact(raw, "value");
        if (raw.value("string").isString()) rawText = raw.value("string").toString();
        r.attributes.push_back({exact(a,"id"), a.value("name").toString(), exact(a,"value"),
                                exact(a,"worst"), exact(a,"thresh"), rawText});
        auto failed = a.value("when_failed").toString();
        bool prefail=a.value("flags").toObject().value("prefailure").toBool();
        if(prefail && a.value("value").isDouble() && a.value("thresh").isDouble() &&
           a.value("thresh").toInt()>0 && a.value("value").toInt()<=a.value("thresh").toInt()) {
            bad=true; r.reasons << QString("ATA prefail attribute %1 reached its normalized threshold").arg(exact(a,"id"));
        }
        if (!failed.isEmpty() && failed != "-") {
            caution = true;
            r.reasons << QString("ATA attribute %1 reports threshold failure: %2").arg(exact(a,"id"), failed);
        }
        // These counts are interpreted only for rotating ATA disks, not unknown SSD vendors.
        if (o.value("rotation_rate").toInt() > 0) {
            int id = a.value("id").toInt();
            if ((id == 5 || id == 197 || id == 198) && positive(exact(raw,"value"))) {
                caution = true; r.reasons << QString("ATA sector warning, attribute %1: %2")
                    .arg(id).arg(exact(raw,"value"));
            }
        }
        if (a.value("id").toInt() == 199 && positive(exact(raw,"value"))) {
            caution = true; r.reasons << "Interface CRC errors recorded; check cable/connection";
        }
    }
    auto nv = o.value("nvme_smart_health_information_log").toObject();
    if (!nv.isEmpty()) {
        r.used = exact(nv,"percentage_used"); r.spare = exact(nv,"available_spare");
        if (r.hours.isEmpty()) r.hours = exact(nv,"power_on_hours");
        if (r.cycles.isEmpty()) r.cycles = exact(nv,"power_cycles");
        if (r.temperature < 0 && nv.value("temperature").isDouble()) {
            int t = nv.value("temperature").toInt(); if (t >= 0 && t <= 200) r.temperature = t;
        }
        if (nv.value("critical_warning").isDouble()) {
            known = true;
            int bits = nv.value("critical_warning").toInt();
            const QStringList names = {"Spare capacity below threshold", "Temperature critical warning",
                "NVM subsystem reliability degraded", "Media is read-only",
                "Volatile memory backup failed", "Persistent memory region warning"};
            for (int bit = 0; bit < names.size(); ++bit) if (bits & (1 << bit)) {
                r.reasons << names[bit]; if (bit >= 2) bad = true; else caution = true;
            }
            if (bits & ~63) { caution = true; r.reasons << "Unknown NVMe critical warning bits"; }
        }
        if (nv.contains("available_spare") && nv.contains("available_spare_threshold") &&
            nv.value("available_spare").toInt() < nv.value("available_spare_threshold").toInt()) {
            caution = true; r.reasons << "Available spare is below the device threshold";
        }
        if (nv.value("percentage_used").toInt() >= 100) {
            caution = true; r.reasons << "Estimated rated endurance consumed (not a failure prediction)";
        }
        if (positive(exact(nv,"media_errors"))) {
            caution = true; r.reasons << "NVMe media/data integrity errors recorded";
        }
        const QStringList keys = {"critical_warning","available_spare","available_spare_threshold",
            "percentage_used","data_units_read","data_units_written","host_reads","host_writes",
            "controller_busy_time","power_cycles","power_on_hours","unsafe_shutdowns","media_errors",
            "num_err_log_entries","warning_temp_time","critical_comp_time"};
        for (const auto &key : keys) if (nv.contains(key) || nv.contains(key + "_s"))
            r.attributes.push_back({{}, key, {}, {}, {}, exact(nv,key)});
    }
    auto scsi=o.value("scsi_error_counter_log").toObject();
    for(const auto &kind:QStringList{"read","write","verify"}) {
        auto counters=scsi.value(kind).toObject();
        QString count=exact(counters,"total_uncorrected_errors");
        if(!count.isEmpty())r.attributes.push_back({{},"scsi_"+kind+"_uncorrected",{},{},{},count});
        if(positive(count)){caution=true;r.reasons<<"SCSI uncorrected errors recorded";}
    }
    QString defects=exact(o,"scsi_grown_defect_list");
    if(!defects.isEmpty())r.attributes.push_back({{},"scsi_grown_defect_list",{},{},{},defects});
    if(positive(defects)){caution=true;r.reasons<<"SCSI grown defect list is not empty";}
    auto test=o.value("ata_smart_data").toObject().value("self_test").toObject().value("status").toObject();
    if(test.contains("value")) {
        int code=test.value("value").toInt()>>4;
        r.selfTestRunning=code==15;
        r.selfTest=code==0?"Self-test completed without errors or has not been run":code==15?"Self-test in progress":code==1?"Self-test aborted by user":code==2?"Self-test interrupted":"Self-test failed";
        if(r.selfTestRunning && test.contains("remaining_percent"))r.selfTest+="\nRemaining: "+exact(test,"remaining_percent")+" %";
    }
    auto ntest=o.value("nvme_self_test_log").toObject();
    if(ntest.contains("current_self_test_operation")) {
        auto operation=ntest.value("current_self_test_operation");
        int code=operation.isObject()?operation.toObject().value("value").toInt():operation.toInt();
        r.selfTestRunning=code==1 || code==2 || code==14;
        r.selfTest=code==0?"No self-test running":r.selfTestRunning?"Self-test in progress":"Unknown self-test status";
        if(r.selfTestRunning && ntest.contains("current_self_test_completion_percent"))r.selfTest+="\nCompleted: "+exact(ntest,"current_self_test_completion_percent")+" %";
    }
    auto nvTests=ntest.value("table").toArray();
    if(!nvTests.isEmpty()) {
        auto result=nvTests[0].toObject().value("self_test_result").toObject();
        if(result.contains("value")) {
            int code=result.value("value").toInt();
            QString last=code==0?"Self-test completed without errors":code==1?"Self-test aborted by user":(code>=5&&code<=7)?"Self-test failed":"Self-test interrupted";
            r.lastSelfTest=last;
            if(code>=5&&code<=7){caution=true;r.reasons<<"Self-test log contains failures";}
        }
    }
    auto scsiTest=o.value("scsi_self_test_0").toObject().value("result").toObject();
    if(scsiTest.contains("value")) {
        int code=scsiTest.value("value").toInt();
        if(code>=3&&code<=7){caution=true;r.reasons<<"Self-test log contains failures";}
        r.lastSelfTest=code==0?"Self-test completed without errors":code==15?"Self-test in progress":code==1?"Self-test aborted by user":code==2?"Self-test interrupted":"Self-test failed";
    }
    auto scsiProgress=o.value("scsi_self_test_status").toObject();
    if(scsiProgress.contains("in_progress"))r.selfTest="No self-test running";
    if(scsiProgress.value("in_progress").toBool()) {
        r.selfTestRunning=true;
        r.selfTest="Self-test in progress";
        if(scsiProgress.contains("completion_percent"))r.selfTest+="\nCompleted: "+exact(scsiProgress,"completion_percent")+" %";
    }
    if (r.temperature >= tempWarning) {
        caution = true; r.reasons << QString("Temperature %1 C meets configured warning threshold %2 C")
            .arg(r.temperature).arg(tempWarning);
    }
    r.state = bad ? State::Bad : caution ? State::Caution :
              (known && !r.partial && !r.unsupported && !r.sleeping) ? State::Good : State::Unknown;
    r.reasons.removeDuplicates();
    if(basic && !r.unsupported && !r.sleeping)r.reasons << "USB diagnostics unavailable; basic information only";
    if (!basic && !known && !r.unsupported && !unknownBridge && !r.sleeping) r.reasons << "Insufficient health status data";
    if (r.reasons.isEmpty()) r.reasons << "No warnings in the reported SMART data; this is not a guarantee against failure";
    return r;
}
QJsonObject redacted(const Reading &r) {
    // Allowlist rather than recursively guessing which vendor fields contain identifiers.
    QJsonArray attrs;
    for (const auto &a : r.attributes) attrs.append(QJsonObject{{"id",a.id},{"name",a.name},
        {"current",a.current},{"worst",a.worst},{"threshold",a.threshold},{"raw",a.raw}});
    return {{"application","DNO.DiskHealth"},{"model",r.model},{"firmware",r.firmware},
        {"protocol",r.protocol},{"capacity_bytes",r.capacity},{"power_on_hours",r.hours},
        {"power_cycles",r.cycles},{"temperature_c",r.temperature < 0 ? QJsonValue() : QJsonValue(r.temperature)},
        {"percentage_used",r.used},{"available_spare",r.spare},{"state",stateText(r.state,false)},
        {"reasons",QJsonArray::fromStringList(r.reasons)},{"attributes",attrs},
        {"self_test_current",r.selfTest},{"self_test_running",r.selfTestRunning},{"self_test_last_log_entry",r.lastSelfTest},
        {"identifiers_redacted",true}};
}
QString stateText(State s, bool ru) {
    switch(s) {
    case State::Good: return ru ? "Норма" : "Good";
    case State::Caution: return ru ? "Внимание" : "Caution";
    case State::Bad: return ru ? "Проблема" : "Bad";
    default: return ru ? "Неизвестно" : "Unknown";
    }
}
}

