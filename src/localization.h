// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QStringList>
#include "health.h"
namespace dh {
QString localized(const QString &message, bool russian);
QStringList localized(const QStringList &messages, bool russian);
QString formatCapacity(const QString &bytes,bool russian);
QString selfTestText(const Reading &reading,bool russian);
QString attributeName(const QString &name, bool russian);
}
