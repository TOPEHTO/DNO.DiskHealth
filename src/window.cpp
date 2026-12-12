// SPDX-License-Identifier: GPL-3.0-or-later
#include "window.h"
#include "localization.h"
#include "presentation.h"
#include "benchmark.h"
#include <QtWidgets>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QSaveFile>
#include <QDBusConnection>
#include <QCryptographicHash>
#include <algorithm>
static QString dataPath(bool demo) {
    auto p=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir().mkpath(p); return p+(demo?"/demo-history.sqlite":"/history.sqlite");
}
class HelpReport : public QTextEdit {
public:
    using QTextEdit::QTextEdit;
    bool viewportEvent(QEvent *event) override {
        if(event->type()==QEvent::ToolTip){
            auto h=static_cast<QHelpEvent*>(event);auto cursor=cursorForPosition(h->pos());
            QString help=cursor.charFormat().toolTip();
            if(help.isEmpty())help=toolTip();
            QToolTip::showText(h->globalPos(),help,this);return true;
        }
        return QTextEdit::viewportEvent(event);
    }
};
class Plot : public QWidget {
public:
    QVector<QPointF> points;
    explicit Plot(QWidget *p=nullptr):QWidget(p) {setMinimumHeight(230);}
    void paintEvent(QPaintEvent *) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
        auto r=rect().adjusted(55,25,-25,-40);
        p.setPen(palette().text().color()); p.drawText(12,18,"°C"); p.drawRect(r);
        if(points.isEmpty()) {p.drawText(r,Qt::AlignCenter,"—");return;}
        double lo=points.first().y()-3,hi=lo+6;
        for(auto v:points) {lo=std::min(lo,v.y()-3);hi=std::max(hi,v.y()+3);}
        double start=points.first().x(),end=std::max(start+1,points.last().x());
        p.drawText(5,r.top()+8,QString::number(hi,'f',0));
        p.drawText(5,r.bottom(),QString::number(lo,'f',0));
        p.drawText(r.left(),height()-12,QDateTime::fromSecsSinceEpoch(qint64(start)).toString("dd.MM HH:mm"));
        p.drawText(r.right()-120,height()-12,QDateTime::fromSecsSinceEpoch(qint64(end)).toString("dd.MM HH:mm"));
        p.setPen(QPen(QColor("#19a985"),2));
        QPolygonF line;
        for(auto v:points) line << QPointF(r.left()+(v.x()-start)/(end-start)*r.width(),r.bottom()-(v.y()-lo)/(hi-lo)*r.height());
        p.drawPolyline(line); for(auto v:line) p.drawEllipse(v,2,2);
    }
};
QString Window::text(const char *en,const char *rus) const {return QString::fromUtf8(ru?rus:en);}
Window::Window(bool d,bool russian):ru(russian),demo(d),backend(d,this),history(dataPath(d)) {
    setWindowTitle(QString("DNO.DiskHealth")+ (demo?text(" · DEMO"," · ДЕМО"):"")); resize(980,740);
    auto *central=new QWidget; setCentralWidget(central); auto *layout=new QVBoxLayout(central);
    auto *top=new QHBoxLayout;
    auto *title=new QLabel("DNO.<b>DiskHealth</b>"); title->setStyleSheet("font-size:24px");
    top->addWidget(title); top->addStretch();
    scanButton=new QPushButton(text("Scan / authorize","Найти диски / авторизация"));
    refreshButton=new QPushButton(text("Refresh","Обновить"));
    top->addWidget(scanButton); top->addWidget(refreshButton); layout->addLayout(top);
    selector=new QComboBox; selector->setObjectName("driveSelector"); selector->setAccessibleName(text("Physical drive","Физический накопитель")); layout->addWidget(selector);
    auto *summary=new QHBoxLayout;
    status=new QLabel(text("Unknown","Неизвестно")); temperature=new QLabel("— °C");
    status->setMinimumWidth(220); status->setStyleSheet("font-size:25px;font-weight:bold;padding:18px");
    temperature->setStyleSheet("font-size:30px;padding:18px");
    summary->addWidget(status); summary->addWidget(temperature); summary->addStretch(); layout->addLayout(summary);
    info=new QLabel; info->setWordWrap(true); info->setTextInteractionFlags(Qt::TextSelectableByMouse); layout->addWidget(info);
    message=new QLabel(demo?text("Synthetic demonstration — no physical disks accessed","Демонстрация: синтетические данные, без доступа к дискам"):
        text("Click Scan to authorize disk diagnostics","Нажмите «Найти диски» для авторизации чтения"));
    message->setObjectName("diagnosticMessage");
    message->setTextFormat(Qt::PlainText);message->setWordWrap(true); message->setTextInteractionFlags(Qt::TextSelectableByMouse); layout->addWidget(message);
    tabs=new QTabWidget; layout->addWidget(tabs,1);
    table=new QTableWidget(0,3); table->setHorizontalHeaderLabels({text("What we check","Что проверяем"),text("Value","Значение"),text("Meaning","Что это значит")});
    table->horizontalHeader()->setSectionResizeMode(0,QHeaderView::Interactive);
    table->horizontalHeader()->setSectionResizeMode(1,QHeaderView::Interactive);
    table->setColumnWidth(0,280);table->setColumnWidth(1,150);table->verticalHeader()->hide();
    table->horizontalHeader()->setSectionResizeMode(2,QHeaderView::Stretch);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);table->setAlternatingRowColors(true);table->setWordWrap(true);
    tabs->addTab(table,text("Drive condition","Состояние накопителя"));
    plot=new Plot; tabs->addTab(plot,text("Temperature history · 90 days","Температура · 90 дней"));
    report=new HelpReport; report->setReadOnly(true); tabs->addTab(report,text("Report (identifiers hidden)","Отчёт"));
    auto *options=new QWidget; auto *form=new QFormLayout(options);
    interval=new QSpinBox; interval->setRange(30,3600); interval->setSuffix(text(" s"," с")); interval->setValue(settings.value("interval",300).toInt());
    threshold=new QSpinBox; threshold->setRange(30,100); threshold->setSuffix(" °C"); threshold->setValue(settings.value("threshold",55).toInt());
    noWake=new QCheckBox; noWake->setChecked(settings.value("noWake",true).toBool());
    dark=new QCheckBox; dark->setChecked(settings.value("dark",false).toBool());
    autoStart=new QCheckBox; autoStart->setChecked(QFile::exists(QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)+"/autostart/org.dno.DiskHealth.desktop"));
    autoStart->setEnabled(!demo);
    form->addRow(text("Refresh interval","Интервал опроса"),interval);
    form->addRow(text("Temperature warning","Предупреждать о температуре"),threshold);
    form->addRow(text("Avoid waking sleeping HDD","Не будить спящий жёсткий диск"),noWake);
    form->addRow(text("Dark theme","Тёмная тема"),dark);
    form->addRow(text("Start at login","Запуск при входе"),autoStart);
    auto *note=new QLabel(text("Monitoring runs while this application is open. Authorization may expire; use Refresh to authorize again. USB bridges may wake drives despite the standby option. History retains 90 days, graph shows the latest 2000 points.",
        "Мониторинг работает, пока приложение запущено. Авторизация может истечь: нажмите «Обновить». Некоторые USB-мосты могут будить диск даже с этой настройкой. История хранится 90 дней; график показывает последние 2000 точек."));
    note->setWordWrap(true); form->addRow(note); tabs->addTab(options,text("Settings","Настройки"));
    driveTools=new QWidget;auto *toolLayout=new QVBoxLayout(driveTools);
    auto *testRow=new QHBoxLayout;
    for(const auto &entry:QList<QPair<QString,QString>>{{"short",text("Short test","Короткий тест")},{"long",text("Extended test","Расширенный тест")},{"abort",text("Abort test","Прервать тест")}}){
        auto *button=new QPushButton(entry.second);testRow->addWidget(button);
        connect(button,&QPushButton::clicked,this,[this,entry]{runOperation(entry.first);});
    }
    toolLayout->addLayout(testRow);testInfo=new QLabel(text("No self-test data","Нет данных самотестирования"));testInfo->setObjectName("selfTestInfo");testInfo->setTextFormat(Qt::PlainText);testInfo->setWordWrap(true);toolLayout->addWidget(testInfo);
    auto *operationForm=new QFormLayout;
    operation=new QComboBox;operation->addItem(text("SMART enabled (0/1)","Встроенная диагностика: выключить / включить (0/1)"),"smart");
    operation->addItem(text("Power management APM (1–254; 255 off)","Энергосбережение APM (1–254; 255 — выкл.)"),"apm");
    operation->addItem(text("Acoustic management AAM (128–254; 0 off)","Уровень шума (AAM) (128–254; 0 — выкл.)"),"aam");
    operation->addItem(text("Standby timer (ATA code 0–255)","Таймер сна (код ATA 0–255)"),"standby");
    operationValue=new QSpinBox;operationValue->setRange(0,1);operationValue->setValue(1);
    connect(operation,qOverload<int>(&QComboBox::currentIndexChanged),this,[this]{auto name=operation->currentData().toString();operationValue->setRange(name=="apm"?1:0,name=="smart"?1:name=="aam"?254:255);operationValue->setValue(name=="smart"?1:name=="apm"?255:0);});
    operationForm->addRow(text("Setting","Параметр"),operation);operationForm->addRow(text("Value","Значение"),operationValue);toolLayout->addLayout(operationForm);
    auto *apply=new QPushButton(text("Apply selected setting…","Применить выбранный параметр…"));toolLayout->addWidget(apply);
    connect(apply,&QPushButton::clicked,this,[this]{runOperation(operation->currentData().toString(),operationValue->value());});
    auto *help=new QLabel(text("Operations depend on drive/controller support. Self-tests may reduce performance. APM/AAM/standby apply to ATA drives; settings may reset after power-off. Standby codes: 0 disabled; 1–240 = 5-second units; 241–251 = 30-minute units; 252 = 21 minutes; 253 vendor-defined; 254 reserved (rejected); 255 = 21m15s. No filesystem repair or erasure is performed.",
        "Возможности зависят от накопителя и контроллера. Самотест может снизить быстродействие. APM/AAM/таймер сна предназначены для ATA; настройки могут сбрасываться после отключения питания. Коды таймера: 0 — выкл.; 1–240 — шаг 5 секунд; 241–251 — шаг 30 минут; 252 — 21 мин.; 253 — значение производителя; 254 — зарезервирован (запрещён); 255 — 21 мин. 15 с. Исправление файловой системы и стирание данных не выполняются."));
    help->setWordWrap(true);toolLayout->addWidget(help);toolLayout->addStretch();tabs->addTab(driveTools,text("Tests and drive settings","Тесты и параметры"));
    auto *speedPage=new QWidget;auto *speedLayout=new QVBoxLayout(speedPage);
    auto *speedHelp=new QLabel(text("Read-only speed test. No files are created or deleted. It reads up to 4 GiB for about 12 seconds, bypassing the system page cache. Close programs using the drive for a more representative result. This may wake a sleeping disk.","Тест скорости чтения: файлы не создаются и не удаляются. Программа читает до 4,29 ГБ примерно за 12 секунд, обходя кэш системы. Для более показательного результата закройте программы, работающие с накопителем. Тест может разбудить спящий диск."));
    speedHelp->setWordWrap(true);speedLayout->addWidget(speedHelp);
    speedButton=new QPushButton(text("Test read speed","Проверить скорость чтения"));speedButton->setObjectName("speedButton");
    speedButton->setToolTip(text("Read data without writing and compare with the USB connection mode","Измерить чтение без записи на накопитель и сопоставить результат с режимом USB. Это не проверка скорости записи и не поиск повреждённых файлов."));speedLayout->addWidget(speedButton);
    speedResult=new QLabel(text("Select a drive and start the test.","Выберите накопитель и запустите тест."));speedResult->setObjectName("speedResult");speedResult->setWordWrap(true);speedResult->setTextFormat(Qt::PlainText);speedResult->setTextInteractionFlags(Qt::TextSelectableByMouse);speedLayout->addWidget(speedResult);speedLayout->addStretch();
    tabs->addTab(speedPage,text("Speed test","Тест скорости"));
    tabs->setTabToolTip(5,text("Measure reading speed and explain the USB connection","Измерить скорость чтения и получить понятный вывод о текущем USB-подключении."));
    speedResult->setToolTip(text("Measured throughput is in MB/s; connection speed is in Mbit/s or Gbit/s","МБ/с — сколько данных прочитано за секунду. Мбит/с и Гбит/с — скорость соединения. Низкая скорость памяти не означает, что порт работает по старому стандарту USB."));
    connect(speedButton,&QPushButton::clicked,this,[this]{
        if(busy || selector->currentIndex()<0)return;
        speedRunning=true;pollQueue.clear();requestIndex=selector->currentIndex();setBusy(true);
        speedResult->setText(text("Reading… Usually about 12 seconds after authorization. A stalled device may time out.","Чтение… Обычно около 12 секунд после подтверждения доступа. Если устройство не отвечает, тест завершится по времени ожидания."));
        backend.benchmark(selector->currentData().toString());
    });
    connect(&backend,&Backend::benchmarkReady,this,[this](const QJsonObject &result){
        speedRunning=false;setBusy(false);
        speedResult->setText((demo?text("DEMO: simulated measurement\n\n","ДЕМО: пример результата, скорость не измерялась\n\n"):QString())+dh::speedConclusion(result,ru));
    });
    connect(&backend,&Backend::operated,this,[this](const QString &m,const QByteArray &snapshot){
        if(snapshot.isEmpty()){setBusy(false);message->setText(dh::localized(m,ru));QTimer::singleShot(1000,this,[this]{refresh(true);});return;}
        auto data=QJsonDocument::fromJson(snapshot).object();
        if(data.contains("error")){fail(data.value("error").toString());message->setText(text("Command accepted. ","Команда принята. ")+message->text());}
        else showReading(snapshot);
    });
    auto *bottom=new QHBoxLayout; auto *about=new QLabel("0.4.0 · GPL-3.0-or-later · smartmontools");
    bottom->addWidget(about); bottom->addStretch(); exportButton=new QPushButton(text("Export report…","Экспорт отчёта…")); exportButton->setEnabled(false); bottom->addWidget(exportButton); layout->addLayout(bottom);
    connect(scanButton,&QPushButton::clicked,this,&Window::scan);
    connect(refreshButton,&QPushButton::clicked,this,[this]{refresh(true);});
    connect(exportButton,&QPushButton::clicked,this,&Window::exportReport);
    connect(selector,qOverload<int>(&QComboBox::currentIndexChanged),this,[this] {
        speedResult->setText(text("Start a new test for this drive.","Запустите новый тест для этого накопителя."));
        lastSuccess={}; lastFailure.clear(); reading={}; testInfo->clear(); table->setRowCount(0); report->clear(); info->clear(); exportButton->setEnabled(false);
        status->setText(dh::stateText(dh::State::Unknown,ru)); temperature->setText("— °C");
        plot->points=history.temperatures(identity()); plot->update();
        QTimer::singleShot(600,this,[this]{refresh(true);});
    });
    connect(&backend,&Backend::discovered,this,[this](const QJsonArray &a){
        QSignalBlocker blocked(selector);
        speedResult->setText(text("Drive list updated; start a new test.","Список накопителей обновлён. Запустите новый тест."));
        devices=a; selector->clear();
        reading={}; lastSuccess={}; lastFailure.clear(); table->setRowCount(0); report->clear(); info->clear(); exportButton->setEnabled(false);
        status->setText(dh::stateText(dh::State::Unknown,ru)); temperature->setText("— °C");
        plot->points.clear();plot->update();
        for(auto v:a) {auto o=v.toObject(); selector->addItem(o.value("label").toString()+" · "+o.value("node").toString(),o.value("id").toString());selector->setItemData(selector->count()-1,text("View this drive: ","Посмотреть этот накопитель: ")+o.value("label").toString(),Qt::ToolTipRole);}
        setBusy(false);
        if(!a.isEmpty())QTimer::singleShot(700,this,[this]{refresh(false);});
        message->setText(a.isEmpty()?text("No supported physical drives found","Поддерживаемые физические накопители не найдены"):text("Drives detected","Накопители обнаружены"));
    });
    connect(&backend,&Backend::received,this,&Window::showReading);
    connect(&backend,&Backend::failed,this,&Window::fail);
    connect(&timer,&QTimer::timeout,this,[this]{
        if(busy || !pollQueue.isEmpty()) return;
        if(devices.isEmpty()){requestIndex=-1;setBusy(true);backend.discover(false);return;}
        for(int i=0;i<devices.size();++i) pollQueue.append(i);
        nextPoll();
    }); timer.start(interval->value()*1000);
    connect(interval,qOverload<int>(&QSpinBox::valueChanged),this,[this](int n){settings.setValue("interval",n);timer.start(n*1000);});
    connect(threshold,qOverload<int>(&QSpinBox::valueChanged),this,[this](int n){settings.setValue("threshold",n);refresh(false);});
    connect(noWake,&QCheckBox::toggled,this,[this](bool b){settings.setValue("noWake",b);});
    connect(dark,&QCheckBox::toggled,this,[this](bool b){settings.setValue("dark",b);applyTheme();});
    connect(autoStart,&QCheckBox::toggled,this,&Window::setAutostart);
    if(QSystemTrayIcon::isSystemTrayAvailable()) {
        tray=new QSystemTrayIcon(QIcon::fromTheme("org.dno.DiskHealth",style()->standardIcon(QStyle::SP_DriveHDIcon)),this);
        auto *menu=new QMenu(this); menu->setToolTipsVisible(true); menu->addAction(text("Show","Открыть"),this,[this]{showNormal();raise();activateWindow();});
        menu->addAction(text("Quit","Выход"),qApp,&QCoreApplication::quit); for(auto action:menu->actions())action->setToolTip(action==menu->actions().first()?text("Open the main window","Показать окно с накопителями"):text("Stop monitoring and exit","Завершить программу и остановить наблюдение")); tray->setContextMenu(menu);
        connect(tray,&QSystemTrayIcon::activated,this,[this](auto reason){if(reason==QSystemTrayIcon::Trigger){showNormal();raise();}});
        tray->setToolTip("DNO.DiskHealth"); tray->show();
    }
    connect(&testTimer,&QTimer::timeout,this,[this]{if(reading.selfTestRunning && lastFailure.isEmpty() && !busy && pollQueue.isEmpty())refresh(false);});
    testTimer.start(15000);
    scanButton->setToolTip(text("Find connected drives and request access","Обновить список подключённых накопителей. Если потребуется, система попросит пароль для чтения данных."));
    refreshButton->setToolTip(text("Read this drive again","Получить свежие сведения о выбранном накопителе. При необходимости подтвердите доступ."));
    selector->setToolTip(text("Choose a connected drive","Выберите накопитель, состояние которого хотите посмотреть."));
    exportButton->setToolTip(text("Save a readable report or technical JSON","Сохранить понятный текстовый отчёт или технические данные JSON. Серийный номер в файл не попадёт."));
    interval->setToolTip(text("Seconds between automatic readings","Как часто обновлять сведения. Значение указано в секундах; программа должна оставаться запущенной."));
    threshold->setToolTip(text("Temperature that triggers a warning","При этой температуре программа покажет предупреждение. Это ваш порог, а не предел производителя."));
    noWake->setToolTip(text("Skip sleeping hard drives when supported","По возможности не раскручивать спящий жёсткий диск ради проверки. Некоторые USB-переходники всё равно будят диск."));
    dark->setToolTip(text("Use dark window colors","Сделать фон окна тёмным."));
    autoStart->setToolTip(text("Start monitoring after sign-in","Запускать программу при входе в вашу учётную запись."));
    operation->setToolTip(text("Choose a drive setting","Выберите, какую настройку накопителя изменить. Поддержка зависит от модели."));
    const QStringList operationHelp={text("Enable or disable built-in diagnostics: 1 on, 0 off","Встроенная проверка состояния: 1 — включить, 0 — выключить. Поддерживается не всеми накопителями."),text("Power saving: 1 maximum saving, 254 performance, 255 disabled","Энергосбережение: 1 — экономить больше, 254 — предпочитать скорость, 255 — отключить. Значения до 128 могут разрешать остановку двигателя."),text("Noise: 128 quiet, 254 fast, 0 disabled","Шум жёсткого диска: 128 — тише, 254 — быстрее, 0 — отключить регулировку. На SSD обычно не действует."),text("Drive sleep timer code; the decoded duration is shown below","Время до остановки двигателя задаётся кодом. Ниже показано, сколько времени означает выбранное значение.")};
    for(int i=0;i<operation->count();++i)operation->setItemData(i,operationHelp[i],Qt::ToolTipRole);
    auto *valueMeaning=new QLabel;valueMeaning->setWordWrap(true);operationForm->addRow(valueMeaning);
    auto describeValue=[this,valueMeaning,operationHelp]{
        QString h=operationHelp[operation->currentIndex()];
        if(operation->currentData().toString()=="standby"){
            int v=operationValue->value();int seconds=v>=1&&v<=240?v*5:v>=241&&v<=251?(v-240)*1800:v==252?1260:v==255?1275:0;
            h=v==0?text("Sleep timer disabled","Автоматический сон отключён"):seconds?text("Time before sleep: ","До перехода в сон: ")+QString::number(seconds/60)+text(" min "," мин ")+QString::number(seconds%60)+text(" s"," с"):text("This code has no portable meaning; choose another value","Для этого кода нельзя надёжно определить время. Выберите другое значение.");
        }
        operationValue->setToolTip(h);valueMeaning->setText(h);valueMeaning->setToolTip(h);
    };
    connect(operationValue,qOverload<int>(&QSpinBox::valueChanged),this,describeValue);connect(operation,qOverload<int>(&QComboBox::currentIndexChanged),this,describeValue);describeValue();
    apply->setToolTip(text("Confirm and apply the selected drive setting","Показать подтверждение и применить настройку к выбранному накопителю. Система может попросить пароль."));
    for(auto button:driveTools->findChildren<QPushButton*>())if(button!=apply)button->setToolTip(button->text()==text("Abort test","Прервать тест")?text("Stop the running test","Остановить запущенную внутреннюю проверку накопителя."):text("Start the drive's internal test; files are not erased","Запустить внутреннюю проверку накопителя без стирания файлов. Расширенный тест проверяет больше и длится дольше; скорость диска может снизиться."));
    const QStringList tabHelp={text("Values with units and explanations","Показатели состояния с единицами и пояснениями. Наведите мышь на любую строку."),text("Recorded temperatures","Как менялась температура, пока программа была запущена. Значения — в градусах Цельсия."),text("Readable report without serial numbers","Понятный отчёт о выбранном накопителе без серийного номера. Пояснения можно прочитать прямо в тексте."),text("Monitoring preferences","Частота обновления, предупреждения, внешний вид и запуск программы."),text("Internal tests and drive settings","Внутренние проверки и настройки накопителя. Доступность зависит от его модели.")};
    for(int i=0;i<tabHelp.size();++i){tabs->setTabToolTip(i,tabHelp[i]);tabs->widget(i)->setToolTip(tabHelp[i]);}
    report->setContextMenuPolicy(Qt::NoContextMenu);
    status->setToolTip(text("Assessment from available diagnostics","Оценка по данным самого накопителя. «Подключён» подтверждает только наличие устройства, а не его исправность."));
    temperature->setToolTip(text("Internal temperature in Celsius","Температура внутри накопителя в градусах Цельсия."));
    info->setToolTip(text("Drive identification and total capacity","Модель, версия встроенной программы, заводской серийный номер и полный объём накопителя. Объём не показывает свободное место."));
    testInfo->setToolTip(text("Current test and separately the previous log entry","Ход текущей проверки и отдельно результат предыдущей. Старый результат не означает, что текущая проверка уже завершена."));
    applyTheme(); QTimer::singleShot(0,this,&Window::scan);
    if(!history.error.isEmpty()) statusBar()->showMessage(dh::localized(history.error,ru));
}
QString Window::identity() const {int i=selector->currentIndex();return i>=0 && i<devices.size()?devices[i].toObject().value("identity").toString():QString();}
void Window::setBusy(bool v) {busy=v;speedButton->setEnabled(!v&&selector->count()>0);scanButton->setEnabled(!v);refreshButton->setEnabled(!v&&selector->count()>0);selector->setEnabled(!v);driveTools->setEnabled(!v&&selector->count()>0);}
void Window::scan() {if(busy)return;requestIndex=-1;pollQueue.clear();setBusy(true);message->setText(text("Discovering devices…","Поиск накопителей…"));backend.discover(true);}
void Window::refresh(bool interactive) {
    if(busy||selector->currentIndex()<0)return;
    requestIndex=selector->currentIndex();
    setBusy(true);message->setText(text("Reading diagnostics…","Чтение диагностики…"));
    backend.read(selector->currentData().toString(),noWake->isChecked(),interactive);
}
void Window::nextPoll() {
    if(busy || pollQueue.isEmpty()) return;
    requestIndex=pollQueue.takeFirst();
    if(requestIndex>=devices.size()) {pollQueue.clear();return;}
    setBusy(true);
    backend.read(devices[requestIndex].toObject().value("id").toString(),noWake->isChecked(),false);
}
void Window::showReading(const QByteArray &bytes) {
    auto incoming=dh::parse(bytes,threshold->value());
    if(!incoming.valid) {fail(incoming.reasons.join("\n"));return;}
    QString id=requestIndex>=0 && requestIndex<devices.size()?devices[requestIndex].toObject().value("identity").toString():identity();
    if(incoming.original.contains("dno_identity")) { id=incoming.original.value("dno_identity").toString(); if(requestIndex>=0 && requestIndex<devices.size()){auto d=devices[requestIndex].toObject();d["identity"]=id;devices[requestIndex]=d;} }
    if(!incoming.partial && incoming.temperature>=0 && !history.add(id,incoming) && !history.error.isEmpty()) statusBar()->showMessage(dh::localized(history.error,ru));
    QString alertId=id.isEmpty() && requestIndex>=0 && requestIndex<devices.size()?devices[requestIndex].toObject().value("id").toString():id;
    if(!demo && tray && (incoming.state==dh::State::Bad||incoming.state==dh::State::Caution) &&
       (!previousStates.contains(alertId)||previousStates.value(alertId)!=incoming.state))
        tray->showMessage("DNO.DiskHealth · "+dh::stateText(incoming.state,ru),incoming.model+"\n"+dh::localized(incoming.reasons,ru).join("\n"),QSystemTrayIcon::Warning);
    previousStates[alertId]=incoming.state;
    setBusy(false);
    QTimer::singleShot(600,this,&Window::nextPoll);
    if(requestIndex!=selector->currentIndex()) return;
    reading=incoming;
    lastFailure.clear();
    lastSuccess=QDateTime::currentDateTime();
    status->setText(dh::stateText(reading.state,ru));
    QString color=reading.state==dh::State::Good?"#159c70":reading.state==dh::State::Caution?"#b77a00":reading.state==dh::State::Bad?"#d04444":"#888888";
    status->setStyleSheet("font-size:25px;font-weight:bold;padding:18px;color:"+color);
    temperature->setText(reading.temperature<0?"— °C":QString::number(reading.temperature)+" °C");
    QStringList details;
    if(!reading.firmware.isEmpty())details<<text("Firmware: ","Версия встроенной программы: ")+reading.firmware.toHtmlEscaped();
    if(!reading.serial.isEmpty())details<<text("Serial: ","Серийный номер: ")+reading.serial.toHtmlEscaped();
    if(!reading.capacity.isEmpty())details<<text("Capacity: ","Объём: ")+dh::formatCapacity(reading.capacity,ru);
    info->setText("<b>"+reading.model.toHtmlEscaped()+"</b><br>"+details.join(" · "));
    temperature->setVisible(reading.temperature>=0);
    if(reading.state==dh::State::Unknown && (reading.unsupported || reading.original.value("dno_basic_only").toBool()))status->setText(text("Connected","Подключён"));
    message->setText((demo?text("DEMO · ","ДЕМО · "):"")+lastSuccess.toString("dd.MM.yyyy HH:mm:ss")+"\n"+dh::localized(reading.reasons,ru).join("\n"));
    auto rows=dh::metrics(reading,ru);table->setRowCount(rows.size());
    for(int row=0;row<rows.size();++row){
        const auto &m=rows[row];QStringList values={m.name,m.value,m.help};
        for(int col=0;col<3;++col){auto item=new QTableWidgetItem(values[col]);item->setToolTip(m.help);table->setItem(row,col,item);}
    }
    table->resizeRowsToContents();
    QTimer::singleShot(0,table,[this]{table->resizeRowsToContents();});
    report->setPlainText(plainReport());
    for(const auto &m:rows){auto cursor=report->document()->find(m.name+": "+m.value);if(!cursor.isNull()){QTextCharFormat fmt;fmt.setToolTip(m.help);cursor.mergeCharFormat(fmt);}}
    testInfo->setText(dh::selfTestText(reading,ru));
    exportButton->setEnabled(true);
    plot->points=history.temperatures(identity());plot->update();
}
void Window::fail(const QString &error) {
    if(speedRunning){speedRunning=false;setBusy(false);speedResult->setText(text("Speed test failed: ","Тест скорости не завершён: ")+dh::localized(error,ru));return;}
    if(error.startsWith("Authorization") || error.startsWith("Authentication"))pollQueue.clear();
    QTimer::singleShot(600,this,&Window::nextPoll);
    if(requestIndex>=0 && requestIndex!=selector->currentIndex()) {setBusy(false);statusBar()->showMessage(dh::localized(error,ru));return;}
    lastFailure=error;
    const QString translated=dh::localized(error,ru);
    testInfo->setText(text("Current self-test status is unavailable: reading failed. Refresh and authorize again.","Текущее состояние самотеста неизвестно: данные не обновлены. Нажмите «Обновить» и при необходимости подтвердите авторизацию."));
    temperature->setText("— °C");
    setBusy(false);status->setText(dh::stateText(dh::State::Unknown,ru));
    status->setStyleSheet("font-size:25px;font-weight:bold;padding:18px;color:#888888");
    message->setText(text("Read failed: ","Ошибка чтения: ")+translated+
        (lastSuccess.isValid()?text("\nSTALE data from: ","\nУСТАРЕВШИЕ данные от: ")+lastSuccess.toString(Qt::ISODate):QString()));
}
void Window::exportReport() {
    QString path=QFileDialog::getSaveFileName(this,text("Export","Экспорт"),"diskhealth-report.txt",text("Text (*.txt);;Technical JSON (*.json)","Понятный отчёт (*.txt);;Технические данные (*.json)"));
    if(path.isEmpty())return;
    auto o=dh::redacted(reading);o["measured_at"]=lastSuccess.toString(Qt::ISODate);
    o["exported_at"]=QDateTime::currentDateTime().toString(Qt::ISODate);o["demo"]=demo;
    o["stale"]=!lastFailure.isEmpty() || lastSuccess.secsTo(QDateTime::currentDateTime())>interval->value()*2;
    if(!lastFailure.isEmpty()) o["last_read_error"]=lastFailure;
    QByteArray data=QJsonDocument(o).toJson();
    if(path.endsWith(".txt",Qt::CaseInsensitive)) {
        QString plain=plainReport();
        if(o["stale"].toBool()) plain=text("STALE MEASUREMENT\n","УСТАРЕВШЕЕ ИЗМЕРЕНИЕ\n")+plain;
        data=plain.toUtf8();
    }
    QSaveFile f(path);
    if(!f.open(QIODevice::WriteOnly)||f.write(data)!=data.size()||!f.commit())
        QMessageBox::warning(this,"DNO.DiskHealth",f.errorString());
}
void Window::applyTheme() {
    qApp->setStyleSheet(dark->isChecked()?
        "QWidget{background:#18232f;color:#e6edf3} QTableView,QTextEdit,QComboBox,QSpinBox{background:#223141;alternate-background-color:#293b4e} QPushButton{background:#304b60;padding:7px;border:1px solid #537087;border-radius:4px} QPushButton:disabled{color:#80909b} QHeaderView::section{background:#304b60;padding:5px}":"");
}
void Window::setAutostart(bool enabled) {
    QString dir=QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)+"/autostart";
    QString path=dir+"/org.dno.DiskHealth.desktop";
    if(!enabled){if(QFile::exists(path)&&!QFile::remove(path))QMessageBox::warning(this,"DNO.DiskHealth",text("Cannot remove autostart entry","Не удалось удалить автозапуск"));return;}
    QDir().mkpath(dir);QSaveFile f(path);
    QByteArray content="[Desktop Entry]\nType=Application\nName=DNO.DiskHealth\nExec=dno-diskhealth\nIcon=org.dno.DiskHealth\nTerminal=false\n";
    if(!f.open(QIODevice::WriteOnly)||f.write(content)!=content.size()||!f.commit())
        QMessageBox::warning(this,"DNO.DiskHealth",f.errorString());
}
void Window::closeEvent(QCloseEvent *e) {if(tray){hide();e->ignore();}else QMainWindow::closeEvent(e);}


void Window::runOperation(const QString &name,int value) {
    if(busy||selector->currentIndex()<0)return;
    if(name=="aam" && value>0 && value<128){QMessageBox::warning(this,"DNO.DiskHealth",text("Use 0 or 128–254","Укажите 0 или значение от 128 до 254"));return;}
    if(name=="standby" && (value==253 || value==254)){QMessageBox::warning(this,"DNO.DiskHealth",text("Code 254 is reserved","Код 253 зависит от производителя, а 254 запрещён. Выберите другое значение"));return;}
    QString title=name=="short"?text("Short self-test","Короткий самотест"):name=="long"?text("Extended self-test","Расширенный самотест"):name=="abort"?text("Abort self-test","Прерывание самотеста"):operation->currentText()+" = "+QString::number(value);
    pollQueue.clear();setBusy(true);
    if(QMessageBox::question(this,text("Confirm drive operation","Подтвердите операцию"),selector->currentText()+"\n"+title+"\n"+text("Perform this operation?","Выполнить эту операцию?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes){setBusy(false);return;}
    pollQueue.clear();requestIndex=selector->currentIndex();setBusy(true);
    message->setText(text("Performing operation…","Выполнение операции…"));backend.operate(selector->currentData().toString(),name,value);
}
QString Window::plainReport() const {
    QString out="DNO.DiskHealth\n"+lastSuccess.toString(Qt::ISODate)+"\n"+reading.model+"\n"+((reading.state==dh::State::Unknown && (reading.unsupported||reading.original.value("dno_basic_only").toBool()))?text("Connected; health cannot be assessed","Подключён; оценить исправность по имеющимся данным нельзя"):dh::stateText(reading.state,ru))+"\n";
    if(!reading.firmware.isEmpty())out+=text("Firmware version: ","Версия встроенной программы: ")+reading.firmware+"\n";
    out+=dh::localized(reading.reasons,ru).join("\n")+"\n\n";
    if(!reading.selfTest.isEmpty() || !reading.lastSelfTest.isEmpty())out+=dh::selfTestText(reading,ru)+"\n\n";
    for(const auto &m:dh::metrics(reading,ru))out+=m.name+": "+m.value+"\n"+m.help+"\n\n";
    out+=text("Only values with a known meaning and unit are shown. Technical counters remain in the JSON export.","Показаны только значения, для которых известны смысл и единицы. Нерасшифрованные технические счётчики сохранены в отдельном экспорте JSON.");
    return out;
}
void Window::previewPage(int page,int disk,bool night){if(disk>=0&&disk<selector->count())selector->setCurrentIndex(disk);if(page>=0&&page<tabs->count())tabs->setCurrentIndex(page);dark->setChecked(night);}
