// SPDX-License-Identifier: GPL-3.0-or-later
#include <QtTest>
#include <QComboBox>
#include <QLabel>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QPushButton>
#include <QTabWidget>
#include <QTextEdit>
#include <QTextCursor>
#include <QTextCharFormat>
#include "window.h"
class WindowTests: public QObject {
    Q_OBJECT
private slots:
    void startupAndFlash() {
        QTemporaryDir dir;
        qputenv("XDG_DATA_HOME",dir.path().toUtf8());
        qputenv("XDG_CONFIG_HOME",dir.path().toUtf8());
        qputenv("DNO_DISKHEALTH_DEMO_DIR",(QCoreApplication::applicationDirPath()+"/../fixtures").toUtf8());
        Window window(true,true); window.show();
        // No Scan button click: startup must discover and read the first drive.
        QTRY_VERIFY_WITH_TIMEOUT(window.hasReading(),6000);
        auto selector=window.findChild<QComboBox*>("driveSelector");
        auto table=window.findChild<QTableWidget*>();
        QVERIFY(selector);QVERIFY(table);QCOMPARE(selector->count(),5);
        QCOMPARE(table->horizontalHeaderItem(2)->text(),QString::fromUtf8("Что это значит"));
        QCOMPARE(table->item(0,0)->text(),QString::fromUtf8("Полный объём накопителя"));
        auto backend=window.findChild<Backend*>();QVERIFY(backend);
        QSignalSpy reads(backend,&Backend::readRequested);
        selector->setCurrentIndex(1);
        QTRY_VERIFY_WITH_TIMEOUT(window.hasReading(),6000);
        QVERIFY(!reads.isEmpty());QCOMPARE(reads.last().at(0).toString(),QString("nvme"));QVERIFY(reads.last().at(1).toBool());
        auto testInfo=window.findChild<QLabel*>("selfTestInfo");QVERIFY(testInfo);
        QVERIFY(testInfo->text().contains(QString::fromUtf8("Выполнено: 50 %")));
        QVERIFY(testInfo->text().contains(QString::fromUtf8("не результат текущего теста")));
        backend->failed("Authorization required");
        QVERIFY(!testInfo->text().contains("50 %"));
        QVERIFY(testInfo->text().contains(QString::fromUtf8("неизвестно")));
        QFile fixture(QCoreApplication::applicationDirPath()+"/../fixtures/nvme.json");QVERIFY(fixture.open(QIODevice::ReadOnly));
        int requestsBefore=reads.size();
        backend->operated("Operation completed; refresh to see device status",fixture.readAll());
        QVERIFY(testInfo->text().contains(QString::fromUtf8("Выполнено: 50 %")));
        QTest::qWait(1200);QCOMPARE(reads.size(),requestsBefore); // no second authorization/read after the operation snapshot
        selector->setCurrentIndex(3);
        QTRY_VERIFY_WITH_TIMEOUT(window.hasReading(),6000);
        QCOMPARE(table->rowCount(),1);
        QVERIFY(table->item(0,1)->text().contains("32,00"));
        auto message=window.findChild<QLabel*>("diagnosticMessage");
        QVERIFY(message);
        QVERIFY(message->text().contains(QString::fromUtf8("не поддерживает SMART")));
        QVERIFY(!message->text().contains(QString::fromUtf8("Ошибка чтения")));
        selector->setCurrentIndex(4);
        QTRY_VERIFY_WITH_TIMEOUT(window.hasReading(),6000);
        QCOMPARE(table->rowCount(),6);
        for(int row=0;row<table->rowCount();++row)for(int col=0;col<3;++col)QVERIFY(!table->item(row,col)->toolTip().isEmpty());
        for(auto button:window.findChildren<QPushButton*>())QVERIFY2(!button->toolTip().isEmpty(),qPrintable(button->text()));
        for(auto combo:window.findChildren<QComboBox*>()){QVERIFY(!combo->toolTip().isEmpty());for(int i=0;i<combo->count();++i)QVERIFY(!combo->itemData(i,Qt::ToolTipRole).toString().isEmpty());}
        auto tabs=window.findChild<QTabWidget*>();for(int i=0;i<tabs->count();++i)QVERIFY(!tabs->tabToolTip(i).isEmpty());
        auto report=window.findChild<QTextEdit*>();QVERIFY(report->toPlainText().contains(QString::fromUtf8("Полный объём накопителя: 1,20 ТБ")));
        auto cursor=report->document()->find(QString::fromUtf8("Полный объём накопителя: 1,20 ТБ"));QVERIFY(!cursor.isNull());QVERIFY(!cursor.charFormat().toolTip().isEmpty());
        QCOMPARE(tabs->count(),6);selector->setCurrentIndex(3);QTRY_VERIFY_WITH_TIMEOUT(window.hasReading(),6000);
        tabs->setCurrentIndex(5);auto speed=window.findChild<QPushButton*>("speedButton");auto result=window.findChild<QLabel*>("speedResult");QVERIFY(speed);QVERIFY(result);
        QTest::mouseClick(speed,Qt::LeftButton);QVERIFY(!speed->isEnabled());
        QTRY_VERIFY_WITH_TIMEOUT(result->text().contains("USB 2.0"),3000);QVERIFY(speed->isEnabled());QVERIFY(result->text().contains(QString::fromUtf8("скорость не измерялась")));
        selector->setCurrentIndex(4);QVERIFY(!result->text().contains("USB 2.0"));
    }
};
QTEST_MAIN(WindowTests)
#include "test_window.moc"
