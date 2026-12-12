# Validation scope

The release is built from this source archive using the included RPM spec.
The spec runs CTest and a Qt offscreen smoke test that requires actual demo
SMART rows to have loaded; merely opening a window is not considered success.
The test suite covers ATA/NVMe interpretation, normalized thresholds, malformed
and partial responses, exact large integers, export privacy and SQLite schemas.

Version 0.1.1 targets MOS Desktop 12: rosa2021.1, glibc 2.33 and Qt 5.15.
The build environment is a separate rootfs assembled from the official
rosa2021.1 x86_64 RPM repository, hosted inside a QEMU VM. The VM kernel
comes from Alpine Linux; this is not a full MOS desktop or hardware test.
The package spec rejects another platform or glibc version before compiling.
Release validation must inspect generated RPM requirements and ELF symbol
versions: no Qt 6 dependencies and no GLIBC version newer than 2.33.

Actual build commands, results, package checks and remaining manual checks are
recorded in BUILD-REPORT.md distributed alongside the release artifacts.
See TESTING.md for the target-machine checklist. In particular, real SATA,
NVMe and USB hardware, a desktop polkit authentication dialog and full KDE
Wayland/X11 integration need testing on the user's ROSA installation.

Hardware compatibility is not established by fixtures or an emulated disk.


Version 0.2.0 additionally tests unsupported USB SMART, unknown bridge distinction,
SCSI defects, Russian explanations, operation allowlists and automatic UI discovery
with transitions to flash and SAS fixtures. Real operations, controller passthrough,
USB bridge compatibility and desktop authorization still require target hardware.


## Исправления 0.2.1

Ёмкость интерфейса и TXT-отчёта выводится в десятичных ГБ (10^9 байт) или
ТБ (10^12 байт), с двумя знаками после запятой. JSON сохраняет точные байты.
Текущий самотест и последняя запись журнала показаны отдельно. Процент
выводится только для выполняющегося теста. Пока выбранный тест идёт,
его состояние опрашивается раз в 15 секунд без фоновых диалогов пароля.
При ошибке чтения текущий статус теста становится неизвестным.
Выбор диска пользователем разрешает интерактивную авторизацию. После команды
сервис возвращает снимок диагностики в рамках того же разрешённого запроса.
Разрешения polkit не кешируются самой программой и не обходятся: при истечении
разрешения фонового чтения требуется «Обновить». Отмена, отсутствие агента,
отказ политики и ошибка службы различаются.
Регрессионные тесты моделируют NVMe с текущим прогрессом 50% и прошлым успешным
тестом, переключение диска с интерактивным чтением и потерю разрешения.
