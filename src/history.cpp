// SPDX-License-Identifier: GPL-3.0-or-later
#include "history.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QDateTime>
#include <QUuid>
#include <QVariant>
namespace dh {
History::History(const QString &path) {
    db = QSqlDatabase::addDatabase("QSQLITE", QUuid::createUuid().toString());
    db.setDatabaseName(path);
    if (!db.open()) { error = db.lastError().text(); return; }
    QSqlQuery q(db);
    if (!q.exec("PRAGMA user_version") || !q.next() || q.value(0).toInt() > 1) {
        error="Unsupported history database schema"; db.close(); return;
    }
    if (!q.exec("CREATE TABLE IF NOT EXISTS readings (device TEXT NOT NULL, time INTEGER NOT NULL, temperature INTEGER, state INTEGER, used TEXT, PRIMARY KEY(device,time))"))
        error = q.lastError().text();
    q.exec("PRAGMA user_version=1");
}
History::~History() { auto n=db.connectionName(); db.close(); db=QSqlDatabase(); QSqlDatabase::removeDatabase(n); }
bool History::add(const QString &id, const Reading &r) {
    if (id.isEmpty() || !r.valid || !db.isOpen()) return false;
    QSqlQuery q(db); q.prepare("INSERT OR REPLACE INTO readings VALUES(?,?,?,?,?)");
    q.addBindValue(id); q.addBindValue(QDateTime::currentSecsSinceEpoch());
    q.addBindValue(r.temperature < 0 ? QVariant() : QVariant(r.temperature));
    q.addBindValue(int(r.state)); q.addBindValue(r.used);
    if (!q.exec()) { error=q.lastError().text(); return false; }
    q.prepare("DELETE FROM readings WHERE time < ?");
    q.addBindValue(QDateTime::currentSecsSinceEpoch()-90LL*86400);
    if (!q.exec()) { error=q.lastError().text(); return false; }
    return true;
}
QVector<QPointF> History::temperatures(const QString &id) const {
    QVector<QPointF> out;
    QSqlQuery q(db); q.prepare("SELECT time, temperature FROM readings WHERE device=? AND temperature IS NOT NULL ORDER BY time DESC LIMIT 2000");
    q.addBindValue(id); if (q.exec()) while(q.next()) out.prepend(QPointF(q.value(0).toLongLong(),q.value(1).toDouble()));
    return out;
}
}

