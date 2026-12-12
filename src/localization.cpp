// SPDX-License-Identifier: GPL-3.0-or-later
#include "localization.h"
#include <QHash>
#include <QLocale>
#include <QRegularExpression>
namespace dh {
QString formatCapacity(const QString &bytes,bool ru) {
    bool ok=false;qulonglong n=bytes.toULongLong(&ok);if(!ok)return QString::fromUtf8("—");
    bool tera=n>=1000000000000ULL;double divisor=tera?1e12:1e9;
    QLocale locale(ru?QLocale::Russian:QLocale::English);locale.setNumberOptions(QLocale::OmitGroupSeparator);
    return locale.toString(double(n)/divisor,'f',2)+(tera?(ru?" ТБ":" TB"):(ru?" ГБ":" GB"));
}
QString selfTestText(const Reading &r,bool ru) {
    QString current=r.selfTest.isEmpty()?(ru?"Текущее состояние самотеста не предоставлено":"Current self-test status unavailable"):localized(r.selfTest.split("\n"),ru).join("\n");
    if(!r.lastSelfTest.isEmpty())current+="\n\n"+QString(ru?"Последняя запись журнала (не результат текущего теста):\n":"Last log entry (not the result of the current test):\n")+localized(r.lastSelfTest,ru);
    return current;
}

QString localized(const QString &s,bool ru) {
 if(!ru)return s;
 static const QHash<QString,QString> map={
{"Direct reading is not supported or device access failed","Прямое чтение недоступно или устройство не удалось открыть. Измерение через кэш не выполняется, чтобы не показать ложную скорость."},
{"Unable to allocate read buffer","Не хватает памяти для теста. Закройте лишние программы и повторите попытку."},
{"Device is too small for a speed test","Система сообщает слишком маленький объём для теста скорости."},
{"Read error during speed test; result discarded","Во время теста возникла ошибка чтения. Скорость не рассчитана по неполным данным. Проверьте подключение и сохраните важные файлы."},
{"Speed measurement failed","Не удалось получить корректное измерение скорости."},
{"Speed test is unavailable for this RAID target","Для этого диска за RAID-контроллером прямой тест скорости недоступен."},

{"USB diagnostics unavailable; basic information only","Флешка или USB-диск подключены, но не передают данные о своём состоянии. Доступны модель и объём. Это не означает поломку: устройство или USB-переходник могут не поддерживать такую проверку."},
{"Authorization required","Срок разрешения на чтение истёк или разрешение ещё не получено. Нажмите «Обновить» для авторизации."},
{"Authentication agent unavailable","Недоступен агент авторизации рабочего стола polkit. Войдите в локальный графический сеанс и повторите попытку."},
{"Authentication cancelled","Запрос авторизации отменён. Для повторной попытки нажмите «Обновить»."},
{"Authorization service error","Ошибка службы авторизации polkit. Проверьте службу polkit и журнал системы."},
{"Unknown self-test status","Устройство сообщило неизвестное состояние самотеста"},

{"Self-test completed without errors or has not been run","Самотест завершён без ошибок или ещё не запускался"},
{"Self-test completed without errors","Самотест завершён без ошибок"},
{"Self-test in progress","Выполняется самотест"},
{"Self-test aborted by user","Самотест прерван пользователем"},
{"Self-test interrupted","Самотест прерван"},
{"Self-test failed","Самотест завершился с ошибкой"},
{"No self-test running","Самотест сейчас не выполняется"},

{"Invalid JSON diagnostic response","Некорректный ответ диагностики JSON"},
{"Unsupported smartctl JSON format","Неподдерживаемая версия формата smartctl"},
{"Device reports SMART failure","Накопитель сообщает о неисправности SMART"},
{"smartctl command or internal error","Ошибка команды или внутренняя ошибка smartctl"},
{"Device unavailable, identification failed, or drive sleeping","Устройство недоступно, не опознано или находится в спящем режиме"},
{"Some diagnostic commands failed; data is incomplete","Часть диагностических команд не выполнена; данные неполные"},
{"SMART failure reported in exit status","smartctl сообщает о неисправности SMART"},
{"Prefail attribute has reached its threshold","Один из важных показателей вышел за безопасную границу производителя"},
{"An attribute crossed its threshold in the past","Ранее один из показателей пересекал порог"},
{"Device error log contains historical entries","В журнале устройства есть записи о прошлых ошибках"},
{"Self-test log contains failures","В журнале самотестирования есть ошибки"},
{"Interface CRC errors recorded; check cable/connection","При передаче данных возникали ошибки. Проверьте кабель и разъёмы."},
{"Spare capacity below threshold","Резервная ёмкость ниже порога"},
{"Temperature critical warning","Критическое предупреждение о температуре"},
{"NVM subsystem reliability degraded","Надёжность подсистемы памяти снижена"},
{"Media is read-only","Накопитель перешёл в режим только для чтения"},
{"Volatile memory backup failed","Отказ резервного питания энергозависимой памяти"},
{"Persistent memory region warning","Предупреждение области постоянной памяти"},
{"Unknown NVMe critical warning bits","Накопитель сообщил о дополнительной проблеме, которую эта версия программы пока не умеет расшифровать"},
{"Available spare is below the device threshold","Доступный резерв ниже порога производителя"},
{"Estimated rated endurance consumed (not a failure prediction)","Расчётный ресурс израсходован; это не прогноз момента отказа"},
{"NVMe media/data integrity errors recorded","Зафиксированы ошибки носителя или целостности данных NVMe"},
{"Insufficient health status data","Недостаточно данных для оценки состояния"},
{"No warnings in the reported SMART data; this is not a guarantee against failure","В полученных данных SMART нет предупреждений; это не гарантирует отсутствие будущих отказов"},
{"Authorization denied or request rate exceeded","Не удалось получить разрешение. Нажмите «Обновить» и подтвердите авторизацию"},
{"Authorization denied","Авторизация не разрешена. Нажмите «Обновить» и подтвердите запрос"},
{"Unknown device; rescan required","Неизвестное устройство; повторите поиск дисков"},
{"Device disconnected or replaced; rescan required","Устройство отключено или заменено; повторите поиск дисков"},
{"Cannot start system diagnostic tool","Не удалось запустить системную диагностику"},
{"Diagnostic command timed out","Истекло время ожидания диагностики"},
{"Diagnostic output too large","Ответ диагностики превышает допустимый размер"},
{"Diagnostic process crashed","Процесс диагностики аварийно завершился"},
{"smartctl returned invalid JSON","smartctl вернул некорректный ответ JSON"},
{"Invalid service response","Некорректный ответ системной службы"},
{"Demo fixtures not found","Не найдены демонстрационные данные"},
{"Unsupported history database schema","Неподдерживаемая версия базы истории"},
{"SMART is not supported by this device","Устройство не поддерживает SMART — встроенную проверку состояния. Модель и объём доступны, но оценить исправность по этим данным нельзя"},
{"USB bridge is not recognized; SMART availability is unknown","USB-контроллер не распознан smartctl. Доступность SMART неизвестна; это не означает поломку накопителя"},
{"SMART is disabled on this device","SMART отключён на устройстве"},
{"Device is sleeping; reading skipped","Накопитель спит; чтение пропущено согласно настройке"},
{"SCSI uncorrected errors recorded","В журнале SCSI есть неисправленные ошибки"},
{"SCSI grown defect list is not empty","Список появившихся дефектов SCSI не пуст"},
{"Operation completed; refresh to see device status","Команда выполнена; обновите данные, чтобы увидеть состояние устройства"},
{"Operation failed or is not supported by this device","Команда не выполнена или не поддерживается устройством"},
{"Device identity cannot be verified; read diagnostics again","Не удалось подтвердить идентичность диска. Повторите чтение диагностики"},
{"Invalid operation or value","Недопустимая операция или значение"},
{"Device is busy with another request","Для устройства уже выполняется запрос"},
{"Unsupported device type","Неподдерживаемый тип устройства"}
 };
 if(s.startsWith("Remaining: "))return "Осталось: "+s.mid(11);
 if(s.startsWith("Completed: "))return "Выполнено: "+s.mid(11);
 if(map.contains(s))return map.value(s);
 { auto m=QRegularExpression("^ATA prefail attribute (\\d+) reached its normalized threshold$").match(s); if(m.hasMatch()) { QString t="Важный показатель диска № %1 достиг опасного значения по оценке производителя"; for(int i=1;i<=m.lastCapturedIndex();++i)t=t.arg(m.captured(i)); return t; }}
 { auto m=QRegularExpression("^ATA attribute (\\d+) reports threshold failure: (.*)$").match(s); if(m.hasMatch()) { QString t="Показатель ATA %1 сообщает о пересечении порога: %2"; for(int i=1;i<=m.lastCapturedIndex();++i)t=t.arg(m.captured(i)); return t; }}
 { auto m=QRegularExpression("^ATA sector warning, attribute (\\d+): (.*)$").match(s); if(m.hasMatch()) { QString t="Обнаружены проблемные участки диска. Код проверки: %1; количество участков: %2"; for(int i=1;i<=m.lastCapturedIndex();++i)t=t.arg(m.captured(i)); return t; }}
 { auto m=QRegularExpression("^Temperature (\\d+) C meets configured warning threshold (\\d+) C$").match(s); if(m.hasMatch()) { QString t="Температура %1 °C достигла заданного порога %2 °C"; for(int i=1;i<=m.lastCapturedIndex();++i)t=t.arg(m.captured(i)); return t; }}
 if(s.contains("org.freedesktop.DBus") || s.contains("service",Qt::CaseInsensitive))return "Системная служба недоступна. Проверьте установку пакета и журнал службы";
 return "Системное сообщение (исходный текст): " + s;
}
QStringList localized(const QStringList &messages,bool ru){QStringList out;for(const auto &s:messages)out<<localized(s,ru);return out;}
QString attributeName(const QString &s,bool ru){if(!ru)return s;static const QHash<QString,QString> map={
{"Direct reading is not supported or device access failed","Прямое чтение недоступно или устройство не удалось открыть. Измерение через кэш не выполняется, чтобы не показать ложную скорость."},
{"Unable to allocate read buffer","Не хватает памяти для теста. Закройте лишние программы и повторите попытку."},
{"Device is too small for a speed test","Система сообщает слишком маленький объём для теста скорости."},
{"Read error during speed test; result discarded","Во время теста возникла ошибка чтения. Скорость не рассчитана по неполным данным. Проверьте подключение и сохраните важные файлы."},
{"Speed measurement failed","Не удалось получить корректное измерение скорости."},
{"Speed test is unavailable for this RAID target","Для этого диска за RAID-контроллером прямой тест скорости недоступен."},

{"USB diagnostics unavailable; basic information only","Флешка или USB-диск подключены, но не передают данные о своём состоянии. Доступны модель и объём. Это не означает поломку: устройство или USB-переходник могут не поддерживать такую проверку."},
{"Reallocated_Sector_Ct","Переназначенные секторы"},
{"Current_Pending_Sector","Нестабильные секторы"},
{"Offline_Uncorrectable","Неисправимые секторы"},
{"UDMA_CRC_Error_Count","Ошибки CRC интерфейса"},
{"Raw_Read_Error_Rate","Ошибки чтения"},
{"Spin_Up_Time","Время раскрутки"},
{"Start_Stop_Count","Циклы запуска и остановки"},
{"Seek_Error_Rate","Ошибки позиционирования"},
{"Power_On_Hours","Часы работы"},
{"Spin_Retry_Count","Повторные раскрутки"},
{"Power_Cycle_Count","Число включений"},
{"Temperature_Celsius","Температура"},
{"Airflow_Temperature_Cel","Температура воздушного потока"},
{"Load_Cycle_Count","Циклы парковки головок"},
{"Reallocated_Event_Count","События переназначения секторов"},
{"Command_Timeout","Тайм-ауты команд"},
{"Reported_Uncorrect","Зарегистрированные неисправимые ошибки"},
{"Wear_Leveling_Count","Счётчик выравнивания износа"},
{"Total_LBAs_Written","Записанные логические блоки"},
{"Total_LBAs_Read","Прочитанные логические блоки"},
{"Power-Off_Retract_Count","Аварийные парковки головок"},
{"Hardware_ECC_Recovered","Ошибки, исправленные ECC"},
{"critical_warning","Критические предупреждения"},
{"available_spare","Доступный резерв, %"},
{"available_spare_threshold","Порог резерва, %"},
{"percentage_used","Использованный ресурс, %"},
{"data_units_read","Прочитанные единицы данных"},
{"data_units_written","Записанные единицы данных"},
{"host_reads","Команды чтения"},
{"host_writes","Команды записи"},
{"controller_busy_time","Время занятости контроллера, мин"},
{"power_cycles","Число включений"},
{"power_on_hours","Часы работы"},
{"unsafe_shutdowns","Небезопасные отключения"},
{"media_errors","Ошибки носителя"},
{"num_err_log_entries","Записи журнала ошибок"},
{"warning_temp_time","Время повышенной температуры, мин"},
{"critical_comp_time","Время критической температуры, мин"},
{"scsi_grown_defect_list","Появившиеся дефекты SCSI"},
{"scsi_read_uncorrected","Неисправленные ошибки чтения SCSI"},
{"scsi_write_uncorrected","Неисправленные ошибки записи SCSI"},
{"scsi_verify_uncorrected","Неисправленные ошибки проверки SCSI"}
};return map.value(s,"Показатель производителя ("+s+")");}
}
