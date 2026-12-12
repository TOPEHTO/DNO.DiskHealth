// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QJsonObject>
#include <QString>
namespace dh {
QString speedConclusion(const QJsonObject &result,bool ru);
int benchmarkWorker(const QString &node,const QString &stamp);
}
