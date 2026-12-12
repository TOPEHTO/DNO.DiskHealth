// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "health.h"
#include <QSqlDatabase>
#include <QPointF>
namespace dh {
class History {
    QSqlDatabase db;
public:
    explicit History(const QString &path);
    ~History();
    QString error;
    bool add(const QString &identity, const Reading &r);
    QVector<QPointF> temperatures(const QString &identity) const;
};
}

