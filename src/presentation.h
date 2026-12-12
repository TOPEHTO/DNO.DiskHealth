// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "health.h"
namespace dh {
struct Metric {QString name,value,help;};
QString multiplyDecimal(QString number,unsigned factor);
QString informationSize(const QString &bytes,bool ru);
QVector<Metric> metrics(const Reading &reading,bool ru);
}
