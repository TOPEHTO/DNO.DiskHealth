// SPDX-License-Identifier: GPL-3.0-or-later
#include "benchmark.h"
#include "presentation.h"
#include <QLocale>
namespace dh {
QString speedConclusion(const QJsonObject &r,bool ru) {
    const double link=r.value("usb_mbps").toDouble(),speed=r.value("read_mb_s").toDouble(),seconds=r.value("seconds").toDouble();
    auto text=[ru](const char *a,const char *b){return QString::fromUtf8(ru?b:a);};
    auto number=[ru](double n){return QLocale(ru?QLocale::Russian:QLocale::English).toString(n,'f',2);};
    QString out=text("Sequential read: ","Последовательное чтение: ")+number(speed)+text(" MB/s"," МБ/с")+"\n";
    out+=text("Read: ","Прочитано: ")+informationSize(r.value("bytes").toString(),ru)+text(" in "," за ")+number(seconds)+text(" s."," с.")+"\n\n";
    if(r.value("usb").toBool()) {
        QString mode;
        if(link==480)mode="USB 2.0 — 480 "+text("Mbit/s","Мбит/с");
        else if(link==12)mode=text("USB Full-Speed — 12 Mbit/s (USB 1.x speed mode)","USB Full-Speed — 12 Мбит/с (скоростной режим USB 1.x)");
        else if(link==1.5)mode="USB Low-Speed — 1,5 "+text("Mbit/s","Мбит/с");
        else if(link==5000)mode=text("USB 5 Gbit/s (USB 3.0 / 3.1 Gen 1 / 3.2 Gen 1)","USB 5 Гбит/с (USB 3.0 / 3.1 Gen 1 / 3.2 Gen 1)");
        else if(link>=10000)mode="USB "+number(link/1000)+text(" Gbit/s"," Гбит/с");
        if(mode.isEmpty())out+=text("The system did not report the USB connection speed. The USB generation cannot be determined from reading speed alone.","Система не сообщила скорость соединения USB. По одному тесту чтения нельзя надёжно определить поколение USB.");
        else {
            out+=text("Current connection: ","Текущее соединение: ")+mode+".\n";
            if(speed>link/8*1.05)out+=text("The result exceeds the link limit: it is inconsistent and cannot be used for a conclusion. Repeat the test.","Результат превышает предел соединения: измерение противоречиво и не подходит для вывода. Повторите тест.");
            else if(link<=480)out+=text("The connection is limited to this mode. This does not prove that the drive cannot support a faster port.","Сейчас соединение ограничено этим режимом. Это не доказывает, что сама флешка не поддерживает более быстрый порт.");
            else if(speed>60)out+=text("The measured read speed exceeds the USB 2.0 theoretical limit and is consistent with the faster connection.","Измеренная скорость чтения выше теоретического предела USB 2.0 и согласуется с более быстрым соединением.");
            else out+=text("The connection is faster than USB 2.0, but the drive reads slowly. This does not change its USB mode; flash memory, controller, hub or other activity may limit performance.","Соединение быстрее USB 2.0, но сам накопитель читает медленнее. Это не превращает его в USB 2.0: скорость могут ограничивать память, контроллер, разветвитель или другая нагрузка.");
        }
    } else out+=text("This is not a USB connection; USB generations do not apply.","Это не USB-подключение; сравнение с поколениями USB здесь неприменимо.");
    if(seconds<2)out+="\n"+text("The measurement was short: repeat it before drawing conclusions.","Измерение получилось коротким: повторите его перед выводами о быстродействии.");
    out+="\n\n"+text("This is a read-only sample, not USB certification, a write-speed test or a full capacity check. 1 MB/s = 1 million bytes per second; 8 bits = 1 byte. USB signaling rates include overhead, so usable throughput is lower.","Это выборочный тест чтения, а не сертификация USB, проверка скорости записи или всего объёма флешки. 1 МБ/с = 1 миллион байт в секунду; 8 бит = 1 байт. Скорость соединения включает служебный обмен, поэтому скорость файлов ниже.");
    return out;
}
}
