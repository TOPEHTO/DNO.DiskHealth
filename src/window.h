// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QMainWindow>
#include <QTimer>
#include <QJsonArray>
#include <QDateTime>
#include <QSystemTrayIcon>
#include <QSettings>
#include "backend.h"
#include "history.h"
class QTabWidget; class QComboBox; class QLabel; class QTableWidget; class QTextEdit; class QSpinBox; class QCheckBox; class QPushButton; class Plot;
class Window : public QMainWindow {
    Q_OBJECT
    bool ru, demo, busy=false, speedRunning=false;
    int requestIndex=-1;
    QList<int> pollQueue;
    Backend backend;
    dh::History history;
    QJsonArray devices;
    dh::Reading reading;
    QDateTime lastSuccess;
    QString lastFailure;
    QComboBox *selector;
    QLabel *status,*temperature,*info,*message;
    QTableWidget *table;
    QTabWidget *tabs;
    QWidget *driveTools;
    QLabel *testInfo;
    QComboBox *operation;
    QSpinBox *operationValue;
    QTextEdit *report;
    QLabel *speedResult;
    QPushButton *speedButton;
    QSpinBox *interval,*threshold;
    QCheckBox *noWake,*dark,*autoStart;
    QPushButton *scanButton,*refreshButton,*exportButton;
    Plot *plot;
    QSystemTrayIcon *tray=nullptr;
    QTimer timer, testTimer;
    QSettings settings;
    QHash<QString,dh::State> previousStates;
    QString text(const char *en,const char *rus) const;
    QString identity() const;
    void scan();
    void refresh(bool interactive);
    void nextPoll();
    void showReading(const QByteArray &bytes);
    void setBusy(bool value);
    void fail(const QString &error);
    void exportReport();
    void applyTheme();
    void setAutostart(bool enabled);
    void runOperation(const QString &name,int value=0);
    QString plainReport() const;
protected:
    void closeEvent(QCloseEvent *event) override;
public:
    Window(bool demoMode,bool russian);
    void previewPage(int page,int disk,bool night);
    bool hasReading() const { return reading.valid && (!reading.attributes.isEmpty() || reading.unsupported || reading.original.value("dno_basic_only").toBool()); }
};

