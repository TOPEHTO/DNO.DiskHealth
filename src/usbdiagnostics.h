// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QJsonObject>
#include <QJsonArray>
namespace dh {
inline QJsonObject usbBasic(QJsonObject o,const QString &model,const QString &capacity) {
    // Preserve all available health information, including genuine failure flags.
    const bool health=o.value("smart_status").toObject().contains("passed") ||
        !o.value("nvme_smart_health_information_log").toObject().isEmpty() ||
        !o.value("ata_smart_attributes").toObject().value("table").toArray().isEmpty() ||
        !o.value("scsi_error_counter_log").toObject().isEmpty() ||
        (o.value("smartctl").toObject().value("exit_status").toInt() & 248);
    if(!o.contains("json_format_version"))o["json_format_version"]=QJsonArray{1,0};
    o["dno_usb"]=true;
    if(o.value("model_name").toString().isEmpty() && o.value("product").toString().isEmpty())o["model_name"]=model;
    if(!o.contains("user_capacity"))o["user_capacity"]=QJsonObject{{"bytes_s",capacity}};
    if(o.value("device").toObject().value("protocol").toString().isEmpty())o["device"]=QJsonObject{{"protocol","USB"}};
    if(!health)o["dno_basic_only"]=true;
    return o;
}
}
