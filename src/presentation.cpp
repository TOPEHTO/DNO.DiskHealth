// SPDX-License-Identifier: GPL-3.0-or-later
#include "presentation.h"
#include "localization.h"
#include <QHash>
#include <QRegularExpression>
namespace dh {
static bool decimal(const QString &s){return QRegularExpression("^[0-9]+$").match(s).hasMatch();}
static QString grouped(QString s){for(int i=s.size()-3;i>0;i-=3)s.insert(i,QChar(0x202f));return s;}
QString multiplyDecimal(QString s,unsigned factor) {
    if(!decimal(s))return {};
    unsigned carry=0;QString out;
    for(int i=s.size()-1;i>=0;--i){unsigned n=s[i].digitValue()*factor+carry;out.prepend(QChar('0'+n%10));carry=n/10;}
    while(carry){out.prepend(QChar('0'+carry%10));carry/=10;}
    while(out.size()>1 && out[0]=='0')out.remove(0,1);
    return out;
}
QString informationSize(const QString &input,bool ru) {
    QString s=multiplyDecimal(input,1);if(s.isEmpty())return ru?"Нет данных":"No data";
    int power=s.size()>12?12:s.size()>9?9:s.size()>6?6:s.size()>3?3:0;
    QStringList units=ru?QStringList{"Б","КБ","МБ","ГБ","ТБ"}:QStringList{"B","KB","MB","GB","TB"};
    if(!power)return grouped(s)+" "+units[0];
    QString integer=s.left(s.size()-power),fraction=s.mid(s.size()-power,2);
    int hundredths=fraction.toInt();
    if(s[s.size()-power+2]>='5')++hundredths;
    if(hundredths==100){hundredths=0;int i=integer.size()-1;for(;i>=0&&integer[i]=='9';--i)integer[i]='0';if(i<0)integer.prepend('1');else integer[i]=QChar(integer[i].unicode()+1);}
    return grouped(integer)+(ru?",":".")+QString::number(hundredths).rightJustified(2,'0')+" "+units[power/3];
}
static QString countUnit(const QString &number,const QString &unit) {
    static const QHash<QString,QStringList> forms={
        {"раз",{"раз","раза","раз"}},{"запросов",{"запрос","запроса","запросов"}},
        {"ошибок",{"ошибка","ошибки","ошибок"}},{"записей",{"запись","записи","записей"}},
        {"секторов",{"сектор","сектора","секторов"}},{"событий",{"событие","события","событий"}},
        {"дефектов",{"дефект","дефекта","дефектов"}}
    };
    if(!forms.contains(unit))return unit;
    int last=number.right(2).toInt(),digit=last%10;
    return forms.value(unit)[last>=11&&last<=14?2:digit==1?0:digit>=2&&digit<=4?1:2];
}
struct Spec{QString title,help,unit;};
QVector<Metric> metrics(const Reading &r,bool ru) {
    QVector<Metric> out;
    auto add=[&](QString name,QString value,QString help){if(!value.isEmpty())out.append({name,value,help});};
    if(!r.capacity.isEmpty())add(ru?"Полный объём накопителя":"Drive capacity",formatCapacity(r.capacity,ru),ru?"Сколько данных помещается на всём накопителе. Это не свободное место. 1 ГБ = 1 миллиард байт, 1 ТБ = 1000 ГБ.":"Total drive capacity, not free space. Decimal GB and TB are used.");
    if(r.temperature>=0)add(ru?"Температура":"Temperature",QString::number(r.temperature)+" °C",ru?"Температура внутри накопителя в градусах Цельсия. Допустимый диапазон зависит от модели.":"Internal temperature in degrees Celsius; limits depend on the model.");
    if(decimal(r.hours))add(ru?"Общее время работы":"Power-on time",grouped(r.hours)+(ru?" ч":" h"),ru?"Сколько часов накопитель был включён за всё время использования.":"Total hours the drive has been powered on.");
    if(decimal(r.cycles))add(ru?"Количество включений":"Power cycles",grouped(r.cycles)+(ru?" "+countUnit(r.cycles,"раз"):" times"),ru?"Сколько раз на накопитель подавалось питание. Это счётчик за всё время использования.":"Lifetime count of power-on cycles.");
    static const QHash<QString,Spec> specs={
        {"available_spare",{"Оставшийся запас памяти","Доля резервной памяти, которой SSD может заменять изношенные участки. Это не свободное место для файлов.","%"}},
        {"available_spare_threshold",{"Минимальный запас памяти","Если запас резервной памяти упадёт ниже этого процента, накопитель сообщит о проблеме.","%"}},
        {"percentage_used",{"Израсходованный ресурс записи","Оценка износа от производителя. 100% означает расход расчётного ресурса, а не точную дату поломки. Значение может быть больше 100%.","%"}},
        {"data_units_read",{"Всего прочитано данных","Объём данных, переданных накопителем компьютеру за всё время. Для NVMe одна единица счётчика равна 512 000 байт; объём приблизительный из-за округления самим устройством.","data"}},
        {"data_units_written",{"Всего записано данных","Объём данных, переданных компьютером накопителю за всё время. Для NVMe одна единица равна 512 000 байт; это не объём файлов, которые сейчас хранятся на диске.","data"}},
        {"host_reads",{"Количество запросов на чтение","Сколько команд чтения накопитель получил от компьютера. Это количество запросов, а не байты.","запросов"}},
        {"host_writes",{"Количество запросов на запись","Сколько команд записи накопитель получил от компьютера. Один запрос может передавать разное количество данных.","запросов"}},
        {"controller_busy_time",{"Время обработки запросов","Суммарное время, когда накопитель обрабатывал запросы компьютера. Счётчик устройства измеряется в минутах.","мин"}},
        {"unsafe_shutdowns",{"Отключения без завершения работы","Сколько раз питание пропало до штатного завершения работы накопителя. Это не обязательно означает потерю файлов.","раз"}},
        {"media_errors",{"Неисправленные ошибки данных","Сколько ошибок чтения, записи или целостности данных накопитель не смог исправить самостоятельно. Важные файлы стоит сохранить на другом носителе.","ошибок"}},
        {"num_err_log_entries",{"Записи в журнале ошибок","Число записей во внутреннем журнале. Среди них могут быть ошибки неподдерживаемых команд, а не только повреждения памяти.","записей"}},
        {"warning_temp_time",{"Время работы с повышенной температурой","Сколько минут температура была выше предупредительного порога производителя, но ниже критического.","мин"}},
        {"critical_comp_time",{"Время работы с критической температурой","Сколько минут температура была на критическом уровне по оценке производителя.","мин"}},
        {"Reallocated_Sector_Ct",{"Участки диска, заменённые резервными","Сектор — небольшой участок для хранения данных. Этот счётчик показывает участки HDD, которые диск заменил резервными из-за проблем.","секторов"}},
        {"Current_Pending_Sector",{"Участки с нестабильным чтением","Секторы HDD, которые не удалось надёжно прочитать и которые ожидают повторной проверки или замены.","секторов"}},
        {"Offline_Uncorrectable",{"Участки, которые не удалось прочитать","Секторы HDD, ошибки чтения которых не удалось исправить при внутренней проверке.","секторов"}},
        {"UDMA_CRC_Error_Count",{"Ошибки передачи данных","Ошибки при обмене между SATA-диском и компьютером. Часто причина в кабеле или разъёме, а не в поверхности диска.","ошибок"}},
        {"Start_Stop_Count",{"Запуски и остановки двигателя","Сколько раз двигатель HDD запускался и останавливался. Это не объём переданных данных.","раз"}},
        {"Power_Cycle_Count",{"Количество включений","Количество включений питания за всё время использования.","раз"}},
        {"Load_Cycle_Count",{"Перемещения головок в парковочное положение","Сколько раз HDD убирал головки в безопасное положение, например при переходе в сон.","раз"}},
        {"Reallocated_Event_Count",{"Попытки замены проблемных участков","Количество событий замены секторов HDD резервными. Одно событие не обязательно равно одному сектору.","событий"}},
        {"Spin_Retry_Count",{"Повторные попытки запуска двигателя","Сколько раз HDD пришлось повторить запуск двигателя после неудачной попытки.","раз"}},
        {"scsi_grown_defect_list",{"Появившиеся дефекты поверхности","Число дефектов, обнаруженных диском SCSI/SAS за время эксплуатации. Заводские дефекты в этот счётчик не входят.","дефектов"}},
        {"scsi_read_uncorrected",{"Неисправленные ошибки чтения","Ошибки, которые диск SCSI/SAS не смог исправить при чтении данных.","ошибок"}},
        {"scsi_write_uncorrected",{"Неисправленные ошибки записи","Ошибки, которые диск SCSI/SAS не смог исправить при записи данных.","ошибок"}},
        {"scsi_verify_uncorrected",{"Неисправленные ошибки проверки","Ошибки, которые диск SCSI/SAS не смог исправить при проверке данных.","ошибок"}}
    };
    bool rotating=r.original.value("rotation_rate").toInt()>0;
    for(const auto &a:r.attributes) {
        if(a.name=="critical_warning") {
            bool ok=false;uint flags=a.raw.toUInt(&ok);if(!ok)continue;
            QStringList values;
            const QStringList names=ru?QStringList{"Заканчивается резервная память","Температура вне допустимого диапазона","Накопитель сообщает о снижении надёжности","Запись заблокирована самим накопителем","Неисправна защита временной памяти","Проблема с постоянной памятью"}:QStringList{"Low spare","Temperature outside limits","Reduced reliability","Read-only mode","Memory backup failure","Persistent memory warning"};
            for(int bit=0;bit<6;++bit)if(flags&(1u<<bit))values<<names[bit];
            if(flags&~63u)values<<(ru?"Дополнительное предупреждение устройства":"Additional device warning");
            add(ru?"Предупреждения накопителя":"Drive warnings",values.isEmpty()?(ru?"Нет":"None"):values.join("; "),ru?"Текущие предупреждения, которые сообщает сам SSD. Здесь показан их смысл вместо числового кода.":"Current warnings reported by the SSD, decoded from the bit flags.");continue;
        }
        if(!specs.contains(a.name)||!decimal(a.raw))continue;
        auto spec=specs.value(a.name);
        if((spec.unit=="секторов"||a.name=="Reallocated_Event_Count"||a.name=="Load_Cycle_Count"||a.name=="Start_Stop_Count"||a.name=="Spin_Retry_Count")&&!rotating)continue;
        if(a.name=="Power_Cycle_Count"&&!r.cycles.isEmpty())continue;
        QString value=spec.unit=="data"?informationSize(multiplyDecimal(a.raw,512000),ru):grouped(a.raw)+" "+(ru?countUnit(a.raw,spec.unit):spec.unit=="%"?"%":spec.unit=="мин"?"min":"count");
        add(ru?spec.title:attributeName(a.name,false),value,ru?spec.help:QString("Lifetime device counter. Unit: ")+(spec.unit=="data"?"decimal bytes (512000 bytes per NVMe unit)":spec.unit=="%"?"percent":spec.unit=="мин"?"minutes":"count"));
    }
    return out;
}
}
