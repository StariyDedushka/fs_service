# Progress

Полный анализ — `docs/customer-corrections-analysis.md`. Решения пользователя —
`docs/customer-corrections-decisions.md`. Все изменения ниже собираются чисто
(`cmake --build .` полный) и проходят `ctest` (2/2) + offscreen smoke test без
новых предупреждений на момент последней проверки.

[x] Requirement 1 — "si3k" → "СИ-3К" в отчёте
    Status: IMPLEMENTED (pdfexportersi3k.cpp, WizardStepSummary.qml)
    Tested: build+smoke, не проверено на реальном устройстве

[x] Requirement 2 — Серийный номер 6 цифр с нулями
    Status: IMPLEMENTED (ProtocolSi3k::parseSerialNumber — корневая причина;
    102/212 уже были корректны по конструкции)
    Tested: build+smoke, не проверено на реальном устройстве

[x] Requirement 3 — Согласование падежей "N минут"
    Status: IMPLEMENTED (pdfexportersi3k.cpp, minutesRu() helper, 3 места)
    Tested: build+smoke

[x] Requirement 4 — РЕЗУЛЬТАТ РЕГИСТРАЦИИ не совпадает с расчётом (СИ-3К)
    Status: IMPLEMENTED (TableModelViolations::hasCriticalViolation() — сравнивает
    ViolationCounters с допуском allowedDuration/isCumulative из
    TableModelIntervals, та же логика, что имел старый, подтверждённо мёртвый
    UnifiedInfoStorage::checkForExceedingViolations(), но без его бага с
    отсутствующими фигурными скобками. Подключено к отчёту через
    ExportDataAggregator's новый std::function<bool()> criticalViolationCheck,
    инжектируемый из ApplicationContext — без нарушения запрета "reports не
    зависит от core".
    Tested: build+ctest+smoke, не проверено визуально на реальном отчёте

[x] Requirement 5 — Период в шапке ≠ период на оси графика (СИ-3К)
    Status: РЕШЕНО как побочный эффект Requirement 16 — миграция си3к на
    ChartExportBridge устранила устаревший chart.png целиком.

[~] Requirement 6/7 — Ручной диапазон + кнопка отключения контроля
    Status: ЧАСТИЧНО РЕАЛИЗОВАНО (Решение #19) — независимые ручки слайдера
    для си3к (threeHandleMode теперь true для всех моделей, не только 102/212),
    расширенный комбобокс (все 10 пар вместо 4 соседних) со скроллом.
    Попутно найден и исправлен реальный баг: DevicePage.qml пропускал
    подтяжку сохранённого на устройстве диапазона для си3к при подключении
    (onAllControlRangesRead() имел явный ранний return для si3k) — теперь
    подтягивается, как у 102/212.
    Кнопка полного отключения контроля (вторая часть Требования #7) —
    ВСЁ ЕЩЁ ОТЛОЖЕНА, не запрошена в этом решении.
    Tested: build+ctest+smoke (0 предупреждений QML). НЕ проверено на
    реальном устройстве.

[x] Requirement 8 — "СИЗ-К" → "СИ-3К" на вкладке Помощь
    Status: IMPLEMENTED (HelpContent.qml)

[x] Requirement 9 — ТМФЦ-212 не находится при переподключении (Bug 2)
    Status: IMPLEMENTED без подтверждения на реальном устройстве, по прямому
    указанию пользователя ("fix without evidence")
    Protocol212::buildResetBaudRateCommand()/parseResetBaudRateResponse()
    переведены на тот же паттерн, что уже исправлен и подтверждён для 102
    (переиспользование команды 230 вместо непроверенной 0x3C).
    ProtocolSi3k НЕ затронут — его baud-rate методы уже полные no-op
    (подтверждено чтением кода, баг к нему не относится).
    ВАЖНО: если не поможет на практике — см. комментарий в
    protocol212.cpp прямо над buildResetBaudRateCommand() для отката.
    Tested: build only, НЕ ПРОВЕРЕНО на реальном приборе.

[x] Requirement 10/22 — Папка + имя файла отчётов
    Status: IMPLEMENTED
    Все 5 экспортёров (PdfExporter102/212/Si3k, ExportTable102/212/Si3k)
    получили setOutputPath(), вызываемый централизованно из
    ExportManager::buildDescriptiveOutputPath() перед генерацией. Формат:
    reports/<модель>_<серийный номер>_<от>_<до>.<pdf|xlsx>, подпапка создаётся
    автоматически. Побочный фикс: PdfExporterSi3k's QPdfWriter был жёстко
    привязан к пути на момент конструирования объекта (никогда не менялся за
    всё время жизни инстанса) — переведён на пересоздание при каждом
    createPdf(), как уже делают ExportTable*. xlsx-вложение в PDF СИ-3К теперь
    ищет файл по имени, производному от собственного пути PDF (та же формула),
    а не по старому жёстко зашитому имени.
    Tested: build+smoke, не проверено визуально на реальном отчёте

[x] Requirement 11 — Контрольные границы не видны на графике в PDF (102/212)
    Status: IMPLEMENTED
    ChartExportBridge::requestChart()/renderRequested() и
    ExportManager::captureChartImage() расширены двумя параметрами
    (controlLower/controlUpper); temp_chart.js's renderExportChart() рисует
    те же bound-датасеты, что уже использует интерактивный график. Учитывает
    Датчик (внутренний/внешний) через ExportManager::generatePdf() — та же
    логика, что уже использует buildChartSeries() для данных.
    Tested: build+smoke only, НЕ проверено визуально (нет реального устройства
    для генерации настоящего отчёта в этой среде)

[ ] Requirement 12 — Индикация "ПАМЯТЬ" — нужна ли?
    Status: INVESTIGATED — IGNORED per решение пользователя ("if not, ignore")
    Подтверждено: устройство никогда не передаёт данные "память
    заполнена"/"использовано хранилище" ни в каком виде — DisplayScreen.qml,
    DeviceStatus, все три протокола проверены, такого поля нет нигде. Ближайший
    кандидат (parseLogSize(), число записей) читается только как проверка
    работоспособности после смены скорости и никогда не сохраняется/не
    доходит до QML. Оставлено как есть.

[x] Requirement 13 — Переименования в Excel-таблице (102/212)
    Status: IMPLEMENTED (exporttable102.cpp, exporttable212.cpp)
    "ТЕРМОРЕГИСТРАТОРА" → "ГИГРОМЕТРА" (только 102/212 — SI-3K's "ТЕРМОРЕГИСТРАТОРА
    СИ-3К" оставлено как есть, это корректный термин для этой модели, устройство
    измеряет только температуру); "Промежуток" → "Интервал времени"; "Норма"/
    "Норма T" → "Диапазоны контроля" (только 102/212, не тронуто для si3k — не
    запрошено для этой модели).

[ ] Requirement 14 — Диапазоны в отчёте ≠ диапазоны на приборе (живой 212)
    Status: ROOT CAUSE FOUND AND FIXED as a side effect of Requirement 15
    (см. ниже) — ExportTable212 хардкодил Internal-датчик независимо от
    выбора "Датчик: Внутренний/Внешний"; теперь использует тот же флаг
    isExternalSensor, что уже использует PDF-график. Наиболее вероятное
    объяснение жалобы заказчика: диапазон был настроен на "Внешнем" датчике
    212, а таблица всегда показывала "Внутренний". НЕ ПРОВЕРЕНО на реальном
    приборе — эта гипотеза логически обоснована находками в коде, но точная
    причина конкретного случая заказчика не подтверждена напрямую.

[x] Requirement 15 — Столбец "Датчик" в Excel-таблице (212)
    Status: IMPLEMENTED (exporttable212.cpp) — строка "Датчик: Внутренний/
    Внешний" в шапке таблицы, тот же флаг isExternalSensor, что уже видит PDF.

[x] Requirement 16 — chart.png (си3к миграция на ChartExportBridge)
    Status: IMPLEMENTED, весь механизм chart.png удалён (унифицировано, а не
    просто обойдено, по указанию пользователя "preferably make the whole
    system unified/standartised"). "si3k" добавлен в ExportManager::
    generatePdf()'s список ChartExportBridge-моделей (temperature-only вызов,
    без влажности); PdfExporterSi3k::drawStatPage() теперь использует
    унаследованный m_temperatureChartImage вместо QImage("chart.png").
    databridge.cpp/.h: saveChartImage()/saveChartRequested полностью удалены
    (не только их вызов) — подтверждено, что ничего больше их не читало.
    temp_chart.js: scheduleSave()/saveChart()/html2canvas-цепочка и связанные
    состояния (isCanvasReady/saveTimeout) удалены целиком. ChartsPage.qml:
    убран проксирующий saveChartImage()/signal saveChartRequested.
    Tested: build+ctest+smoke, не проверено визуально на реальном отчёте

[ ] Requirement 17 — Добавить "журнал" в отчёт
    Status: DEFERRED по решению пользователя ("ignore for now, remember") —
    требование остаётся неспецифицированным

[x] Requirement 18 — Ползунок должен влиять на отчёт (Q2/Решение #3)
    Status: IMPLEMENTED (exportdataaggregator.cpp — getLogData() теперь
    возвращает getFilteredLogData() вместо getLogData(); подтверждено, что
    этот метод используется ИСКЛЮЧИТЕЛЬНО путём генерации отчёта, живой
    экранный график не затронут).
    РЕШЕНО пользователем: статистика си3к-отчёта (Максимальная/Минимальная/
    Средняя температура, Длительность ПЕРЕГРЕВА/ПЕРЕОХЛАЖДЕНИЯ/НОРМА и т.п.)
    ОСТАЁТСЯ за весь документированный период (полный m_logs), а не обрезанный
    ползунком диапазон — намеренно, "it's prone to user-error, so it probably
    won't be implemented". График/таблица в отчёте отражают обрезанный период,
    статистика — весь лог; это теперь подтверждённо корректное поведение, не
    баг. Никаких изменений не требуется.
    Tested: build+ctest, не проверено визуально на реальном отчёте

[ ] Requirement 19 — SD: показать модель/серийный номер
    Status: РЕШЕНО без реализации — пользователь подтвердил игнорировать
    отсутствие серийного номера, задокументировать ограничение (см. финальный
    отчёт). Модель остаётся зашитой в "102" (решение не пересмотрено).

[x] Requirement 20 — SD с несколькими приборами — выбор периода
    Status: IMPLEMENTED. Старая эвристика (скан НАЗАД от новейшей точки,
    остановка на первой границе >6ч, старые сессии отбрасывались безвозвратно)
    заменена на ПРЯМОЙ проход, собирающий ВСЕ границы сессий в
    SDManager::onExtracted(). Новые Q_PROPERTY detectedSessions (QStringList,
    "dd.MM.yyyy HH:mm - dd.MM.yyyy HH:mm" на каждую сессию) и
    selectedSessionIndex — тот же паттерн (общий сигнал statisticsChanged), что
    уже использует lastFileSize/lastPeriodStart и т.д. Новый
    Q_INVOKABLE selectSession(int index) переслаивает уже прочитанные данные
    (m_fullBatch, хранится целиком с момента чтения) и заново эмитит
    logDataReady() — карта НЕ перечитывается при смене периода, тот же путь
    (LogRepository::setLogData()), что и обычное чтение. По умолчанию
    выбирается САМАЯ НОВАЯ сессия — сохраняет прежнее поведение "показываем
    только последнюю" как стартовую точку. SDCardPage.qml: новый ComboBox
    (виден только если сессий > 1) в statsPanel, currentIndex привязан к
    SDManager.selectedSessionIndex, onActivated вызывает SDManager.selectSession().
    Tested: build+ctest+smoke (0 QML-предупреждений). НЕ ПРОВЕРЕНО на реальной
    SD-карте с несколькими сессиями (нет физического устройства в этой среде).

[x] Requirement 21 — Кнопка "извлечь SD-карту"
    Status: IMPLEMENTED (SDManager::ejectCard() — Linux через `eject`,
    Windows через DeviceIoControl/IOCTL_STORAGE_EJECT_MEDIA; SDCardPage.qml)
    Tested: build clean на Linux; Windows-ветка НЕ ПРОВЕРЕНА (нет Windows-машины
    в этой среде) — консервативная, хорошо документированная
    последовательность (lock→dismount→eject), но требует проверки в поле.

[x] Requirement 22 — см. Requirement 10 (одно и то же изменение)

[~] Requirement 23 — Неверные данные отчёта с SD (8 пунктов)
    Status: ЧАСТИЧНО — то, что фактически чинится другими исправлениями:
    название таблицы (через Requirement 13's переименования — общий код с
    102), Датчик (через Requirement 15 — общий код с 212, если применимо к
    SD-сценарию тоже, требует проверки при следующей итерации). Серийный
    номер, диапазон контроля, столбец влажности — НЕВОЗМОЖНО реализовать
    (формат SD-карты физически не содержит этих данных при текущем шаблоне
    "всегда 102"), задокументировано для финального отчёта.

[x] Requirement 24 — "Записать настройки" сообщает об успехе без записи (Bug 1)
    Status: IMPLEMENTED — общий (не для отдельных полей по отдельности)
    механизм "send-read-compare" на уровне SerialManager, как и просил
    пользователь ("manager/protocol-level 'send-read-compare' system").
    SerialManager::writeAllSettings() теперь вызывает новый
    verifySettingsWrite() сразу после всех write-команд и испускает
    settingsWriteFinished(bool success, QStringList failedFields) вместо
    безусловного settingsWriteFinished() без параметров. Проверяются:
    дата/время (тем же read-команда+decodeDateTime, что readDateTimeFromDevice(),
    допуск ±120с), контрольный диапазон (тем же диспетчером control-flags/
    control-ranges, что readControlRange(), сравнение с точностью до градуса),
    интервал измерения и задержка старта (байт-в-байт через ОБЩИЙ примитив
    buildReadEepromCommand(address) по тем же адресам, что использует запись —
    НЕ через buildReadMeasureIntervalCommand()/buildReadStartDelayCommand(),
    которые оказались нерабочими заглушками для 212 и вызвали бы ложные
    срабатывания на каждой записи для этой модели; обнаружено и исправлено в
    процессе реализации, до попадания в собранный билд). Каждое поле
    проверяется, только если протокол вообще поддерживает его запись (те же
    guard'ы supportsMeasureInterval()/supportsStartDelay(), что уже есть на
    стороне записи) — для 102 (где оба false) ничего не пишется и не
    проверяется, как и раньше.
    Дата поверки НЕ ВЕРИФИЦИРУЕТСЯ намеренно: parseInspectionDateTime()
    сломана отдельным, не связанным багом (см.
    docs/customer-corrections-observations.md) — поле по-прежнему пишется,
    просто не участвует в сравнении.
    QML: "красивый попап" (StatusPopup, тот же компонент, что уже используют
    остальные уведомления в MainPage.qml) + звук ошибки добавлены в
    DevicePage.qml (общий хост кнопки "Записать настройки" — используется и
    как отдельная вкладка, и внутри мастера настройки).
    Tested: build+ctest+smoke. НЕ ПРОВЕРЕНО на реальном устройстве — самое
    рискованное протокольное изменение в этом пакете, требует полевой
    проверки прежде чем полагаться на него как на единственную защиту от
    "тихой" неудачной записи.

---

## Что дальше

Весь одобренный пакет реализован: 1, 2, 3, 4, 5, 8, 9, 10/22, 11, 13, 14, 15,
16, 18, 20, 21, 24. Отложено по прямому решению пользователя: 6/7 (ручной
контроль диапазона — "вернёмся позже"), 12 (индикация памяти —
проигнорировано, устройство не передаёт таких данных), 17 (журнал — не
специфицировано), 19/23 (серийный номер/диапазон/влажность из SD — физически
невозможно, задокументировано для покупателя).

Следующий шаг — `docs/customer-corrections-final-report.md` по структуре из
исходного ТЗ (реализовано/решения пользователя/не реализовано/открытые
вопросы/побочные наблюдения).

Каждый пункт собирался (`cmake --build .`) и проверялся (`ctest` + offscreen
smoke) сразу после реализации.
