# Отчёт совместимости Qt 6.11 → Qt 5.11 (Astra Linux)

Статус: **в процессе** — аудит выполняется по подсистемам, результаты добавляются по
мере готовности. Ничего в проекте ещё не изменено — этот документ фиксирует только
находки (Этап 5). Замены выполняются только после согласования (Этап 6/7).

Целевая версия Qt зафиксирована: **5.11.x**, C++17, CMake, x86_64 (Astra Linux —
точная версия дистрибутива и имена пакетов уточняются отдельно, не блокируют этот
аудит, см. переписку в начале сессии).

## Категории (Этап 4)

- **A** — полностью совместимо, изменение не требуется.
- **B** — отличается API, механическая/однозначная замена.
- **C** — отличается тип данных/семантика, требует аккуратной проверки.
- **D** — функциональность отсутствует в Qt5 напрямую — нужно отдельное решение.
- **E** — QML-несовместимость (компонент/свойство/метод отсутствует в Qt5.11).
- **F** — platform-specific / версия-специфичный риск.

## Статус подсистем

| Подсистема | Статус | Раздел |
|---|---|---|
| Графики: QtWebEngine / QtWebChannel / QtMultimedia | ✅ готово | [§1](#1-графики-qtwebengine--qtwebchannel--qtmultimedia) |
| Build system (CMake) | ✅ готово | [§4](#4-build-system-cmake) |
| C++ backend (core/utils/serial/storage/daemon) | ✅ готово | [§3](#3-c-backend-coreutilsserialstoragedaemon) |
| Reports / PDF / Excel (QXlsx) | ✅ готово | [§2](#2-reports--pdf--excel-export) |
| QML/UI (остальные .qml файлы) | ⏳ выполняется (перезапущено после сбоя) | — |

**Сквозная находка, затрагивающая несколько подсистем** (уже подтверждена в §2, ожидается
подтверждение в C++ backend и QML/UI): классы, помеченные `QML_ELEMENT`/`QML_SINGLETON`/
`QML_UNCREATABLE`/`QML_INTERFACE` и `#include <QtQml/qqmlregistration.h>` — этот механизм
декларативной регистрации QML-типов **не существует в Qt 5.11** (появился в Qt 5.15/
полноценно для CMake — в Qt 6.2). См. [QUESTION #002](#question-002) — это одно решение,
которое повлияет на много файлов сразу, отдельно согласовывать per-класс не нужно.

---

## 1. Графики: QtWebEngine / QtWebChannel / QtMultimedia

Полностью прочитаны: `ChartsPage.qml`, `ChartExportView.qml`, `SDCardPage.qml` (только
grep — WebEngine/WebChannel/Multimedia там не встречаются), `Main.qml` (grep),
`src/core/main.cpp`, `src/ui/charts/page.html`, `src/ui/charts/scripts/temp_chart.js`,
`src/ui/charts/scripts/chart-datasets.js`, `src/ui/charts/lib/qwebchannel.js` (заголовок),
`src/ui/charts/lib/chart.umd.min.js` (заголовок), `src/ui/charts/package.json`. Также по
grep-совпадению `SoundEffect`/`QtMultimedia` добавлены `StackedIconButton.qml`,
`BouncyButton.qml`, `MainPage.qml`, хотя формально они вне графиков.

| Файл | Строка/участок | Qt 6 | Qt 5 | Проблема | Категория | Предлагаемая замена |
|---|---|---|---|---|---|---|
| `src/core/main.cpp:7` | `#include <QtWebEngineQuick/QtWebEngineQuick>` | Класс `QtWebEngineQuick`, метод `initialize()` | Вероятно `#include <QtWebEngine/QtWebEngine>` + `QtWebEngine::initialize()` (имя класса/заголовка отличалось до разделения Quick/Widgets в Qt6) | Имя класса/заголовка отличается | B / UNCLEAR | Требует проверки по реальным заголовкам Qt5.11 (`qtwebengine5-dev`), не по памяти |
| `src/core/main.cpp:20` (вызов) vs `:36` (`QApplication a(...)`) | `QtWebEngineQuick::initialize()` вызывается до конструирования `QApplication` | Неизвестно, существовал ли в Qt5.11-эру WebEngine аналогичный явный вызов, и какие `Qt::AA_*`-атрибуты требовались вместо/вместе с ним | **Ключевая зона риска** — неверный порядок инициализации может привести к падению или чёрному экрану чарта | D / UNCLEAR | Не менять без сверки с официальной документацией Qt5.11 WebEngine — вынести на отдельное согласование ([QUESTION], см. ниже) |
| `ChartsPage.qml:4`, `ChartExportView.qml:2` | `import QtWebEngine` (без версии) | `import QtWebEngine 1.x` (точная минорная версия зависит от конкретной сборки Qt5.11.x) | Qt5.11 требует явную версию импорта, Qt6 — нет | B | Добавить версию; точное число — UNCLEAR до получения реальной среды |
| `ChartsPage.qml:5`, `ChartExportView.qml:3` | `import QtWebChannel` (без версии) | `import QtWebChannel 1.x` | Та же причина | B | Аналогично |
| `ChartsPage.qml:9`, `StackedIconButton.qml:3`, `BouncyButton.qml:3`, `MainPage.qml:7` | `import QtMultimedia` (без версии) | `import QtMultimedia 5.x` | Та же причина | B | Аналогично, применить единообразно во всех 4 местах |
| `ChartsPage.qml:238-260` (`WebEngineView`), `:251-253` (`onJavaScriptConsoleMessage`), `:255-259` (`onLoadingChanged`, `WebEngineView.LoadSucceededStatus`), `:242` (`settings.javascriptEnabled`) | Свойства/сигналы `WebEngineView` (Qt6) | Предположительно те же имена существуют в Qt5.11 WebEngine (API исторически стабилен), но не подтверждено | Риск минимальный, но не проверено по реальным заголовкам | A/B, но UNCLEAR | Не менять без верификации — низкий приоритет проверки относительно инициализации выше |
| `ChartsPage.qml:244-249` (комментарий) | Упоминает уже устранённый `WebEngineProfile`/off-the-record паттерн — **в текущем коде профиль не используется вовсе** | Не применимо | Нет активной проблемы | A | Без изменений |
| `ChartsPage.qml:202`, `ChartExportView.qml:33` (`WebChannel.id: "..."`); `ChartsPage.qml:233-236`, `ChartExportView.qml:46-49` (`WebChannel { registeredObjects: [...] }`) | Attached property `WebChannel.id`, тип `WebChannel` | Идентичный механизм — модуль `QtWebChannel` стабилен с Qt5.4 | Совместимо по существу, отличается только версия импорта (см. выше) | A (механизм) / B (импорт) | Менять только импорт |
| `src/ui/charts/lib/qwebchannel.js` (весь файл, вендорится в репозитории) | JS-клиент `QWebChannel`, протокол должен совпадать с нативной C++ стороной | Протокол WebChannel завязан на версию транспорта на обеих сторонах | Файл не генерируется автоматически при сборке — при переходе на Qt5.11 текущий (вероятно Qt6-эры) файл может не совпадать протокольно с нативным `QWebChannel` из Qt5.11 | C | Заменить на файл из `$QT5DIR/resources/qtwebchannel/qwebchannel.js` целевого Qt5.11, а не оставлять как есть — решение не чисто механическое, вынести на согласование |
| `src/ui/charts/lib/chart.umd.min.js` (Chart.js v4.5.1), `temp_chart.js:219` (`new ResizeObserver(...)`) | Не зависит от Qt API напрямую | Работоспособность зависит от версии Chromium, встроенного в Qt5.11 WebEngine (обычно заметно старее, чем в Qt6.11) | `ResizeObserver` появился в Chromium ~64+, вероятно поддерживается, но не подтверждено для конкретной сборки Qt5.11.x | F | Требует проверки версии встроенного Chromium в целевом Qt5.11 WebEngine перед портированием — не Qt-API вопрос, а вопрос конкретной сборки |
| `ChartsPage.qml:450-460,467,472`, `StackedIconButton.qml` (`clickSound`), `BouncyButton.qml` (`clickSound`), `MainPage.qml:416-420,487-491` | `SoundEffect { source; volume }`, `.play()` — используется только этот минимальный набор API | Тот же минимальный API (`source`/`volume`/`play()`) стабилен между Qt5.11 и Qt6.11, несмотря на полную переработку бэкенда QtMultimedia | Различие ограничивается версией импорта модуля | A (API) / B (импорт) | Менять только импорт |
| Корневой `CMakeLists.txt:16`, `src/ui/CMakeLists.txt:123-125` | `Qt6::WebEngineQuick`, `Qt6::WebChannel`, `Qt6::Multimedia` | Вероятно `Qt5::WebEngine` (без "Quick" — в Qt5.11 не было раздельных Quick/Widgets пакетов для QML-интеграции в этом виде), `Qt5::WebChannel`, `Qt5::Multimedia` | Имена CMake-целей отличаются | B / UNCLEAR | Точное имя таргета для Qt5.11 требует проверки по `Qt5WebEngineConfig.cmake` — пересекается с аудитом build-системы |

### Сводка по категориям (графики)

- **A**: WebChannel-протокол и JS-сторона (`temp_chart.js`), Chart.js 4.5.1 сам по себе, `SoundEffect` API, отсутствие активного `WebEngineProfile`-кода.
- **B**: все версии QML-импортов (`QtWebEngine`, `QtWebChannel`, `QtMultimedia`) — механическая правка, но точные минорные числа неизвестны без реальной среды; возможное переименование CMake-таргетов и C++ инициализационного класса.
- **C**: вендоренный `qwebchannel.js` — возможна протокольная несовместимость, нужна замена на файл из целевого Qt5.11 SDK.
- **D**: порядок/необходимость `QtWebEngineQuick::initialize()`-эквивалента в Qt5.11 до создания `QApplication` — см. [QUESTION #001](#question-001) ниже.
- **F**: версия Chromium, встроенного в Qt5.11 WebEngine — влияет на работоспособность `ResizeObserver`/Chart.js/html2canvas/jsPDF.

---

## 2. Reports / PDF / Excel export

Полностью прочитаны все файлы, входящие в `add_library(reports ...)`:
`abstractpdfexporter.h/.cpp`, `abstractexporttable.h/.cpp`, `pdfexporter102.h/.cpp`,
`pdfexporter212.h/.cpp`, `pdfexportersi3k.h/.cpp`, `exporttable102.h/.cpp`,
`exporttable212.h/.cpp`, `exporttablesi3k.h/.cpp`, `exportdataaggregator.h/.cpp`,
`chartexportbridge.h/.cpp`, `databridge.h/.cpp`, `iexportdataprovider.h/.cpp`,
`exportmanager.h/.cpp`, `exportersignalproxy.h`, плюс `src/services/storage/
reportmetadata.h`. Отдельно зафиксировано: `pdfexporter.h/.cpp`,
`pdfexporterdispatcher.h/.cpp`, `exportdispatcher.h/.cpp` физически лежат в этой
директории, но **не входят в сборку** (`add_library(reports ...)` их не перечисляет;
`pdfexporter.cpp` вообще не компилируется в текущем виде — мёртвый код, вне scope
Qt5-порта).

| Файл | Строка/участок | Qt 6 | Qt 5 | Проблема | Категория | Предлагаемая замена |
|---|---|---|---|---|---|---|
| `pdfexportersi3k.cpp:393` | `m_writer.addFileAttachment(...)` | `QPdfWriter::addFileAttachment()` | **Отсутствует до Qt 5.15** | В Qt5.11 нет способа прикрепить файл к PDF через `QPdfWriter` | **D** | Нет прямого эквивалента — либо убрать вложение xlsx в PDF для si3k-отчёта в Qt5-сборке, либо вручную постобрабатывать PDF сторонним способом. См. [QUESTION #003](#question-003) |
| `abstractpdfexporter.h/.cpp`, `pdfexportersi3k.h/.cpp` (весь `QPdfWriter`/`QPainter` слой) | `setPageSize/setPageOrientation/setPageMargins/setResolution`, `QPainter` рисование | Стабильно | Все использованные перегрузки существуют с Qt 5.3+ | Совместимо | **A** | Без изменений |
| `abstractpdfexporter.cpp:174` | `QFont::DemiBold` (символическая константа) | шкала весов 1-1000 | шкала весов 0-99 (числовое значение отличается) | Код везде использует только именованные enum-константы, не сырые числа — поведение сохраняется | **A** | Без изменений (но проверить весь остальной проект на отсутствие сырых int-сравнений веса шрифта) |
| `abstractpdfexporter.h:17`, `abstractexporttable.h:15-16`, `chartexportbridge.h:30`, `databridge.h:15`, `exportersignalproxy.h:11`, `reportmetadata.h:20-21` | `QML_UNCREATABLE`/`QML_INTERFACE`/`QML_ELEMENT`/`QML_SINGLETON` + `#include <QtQml/qqmlregistration.h>` (или `<QtQml/QtQml>`) | Декларативная регистрация через `qt_add_qml_module` (Qt 6.2+) | **Ни макросы, ни заголовок `qqmlregistration.h` не существуют в Qt 5.11** (макросы — Qt 5.15+; заголовок физически отсутствует → ошибка компиляции `fatal error`) | 6 классов теряют видимость в QML без замены | **D** | Ручная регистрация: `qmlRegisterType<T>(...)` (обычные типы), `qmlRegisterSingletonType<T>(...)` (для `ReportMetadata`), `qmlRegisterUncreatableType<T>(...)`/`qmlRegisterInterface<T>(...)` (для интерфейсов) — единая точка вызова вне этой директории. См. [QUESTION #002](#question-002) |
| `exportmanager.h/.cpp` (весь файл) | `Q_PROPERTY`, `Q_INVOKABLE`, `QMap`, `QVariantList`, обычные `connect` через указатели на методы, `QEventLoop`+`QTimer::singleShot` | Стабильно | Идентично | Совместимо | **A** | Без изменений |
| `exportmanager.cpp:139-155` | `connect(...)`/`disconnect(conn)` | Без `Qt::SingleShotConnection` и других Qt6-флагов | Идентично | Совместимо (флаг нигде не используется во всей директории — подтверждено grep) | **A** | Без изменений |
| Весь `reports/` (`QDateTime::fromSecsSinceEpoch(...).toString(...)`, `QByteArray::fromBase64`, `QImage::loadFromData`) | Однопараметрические вызовы, `Qt::LocalTime` по умолчанию | Идентично | Идентично | Совместимо | **A** | Без изменений |
| Весь `reports/` (проверено grep) | — | — | `QVariant::type()/typeId()`, `QRandomGenerator`, `QRegularExpression`, `QStringView`, `QLatin1StringView`, `qsizetype` — нигде не встречаются | Находок нет | — | Не требуется |
| `reports/CMakeLists.txt:51-52` | `Qt6::PrintSupport`, `Qt6::Gui` | Жёстко `Qt6::` | Нужен `Qt5::PrintSupport`/`Qt5::Gui` | Механическая правка build-файла (пересекается с build-system аудитом) | **B** | `Qt${QT_VERSION_MAJOR}::PrintSupport`/`::Gui` — тот же паттерн, что уже используется в `QXlsx/CMakeLists.txt` |

### QXlsx v1.5.0 — статус совместимости с Qt 5.11

Исходники присутствуют в репозитории (`include/QXlsx-1.5.0/`). Собственный
`QXlsx/CMakeLists.txt` явно поддерживает `find_package(QT NAMES Qt6 Qt5 ...)` и
переключает `CMAKE_CXX_STANDARD` в зависимости от найденной версии. Однако
`TestEnv.md` (файл самой библиотеки) перечисляет как протестированные только
**Qt 5.15** и **Qt 6.4.1** — **не Qt 5.11**, с явной оговоркой "as the code is
upgraded, old Qt may not be supported". Публичный API, реально используемый в
`exporttable102/212/si3k.cpp`, не содержит ничего специфичного под Qt6. **Открытый
вопрос, не механическая проверка** — см. [QUESTION #004](#question-004).

### Сводка по категориям (reports/PDF/Excel)

- **A**: весь `QPdfWriter`/`QPainter` слой, `ExportManager`, `QDateTime`/`QByteArray`/
  `QImage` использование, `connect`/`disconnect` без Qt6-флагов, публичный API QXlsx,
  используемый проектом.
- **B**: `reports/CMakeLists.txt`'s `Qt6::` → `Qt5::` (или `Qt${QT_VERSION_MAJOR}::`).
- **D**: `QPdfWriter::addFileAttachment` (нет в 5.11); 6 классов с `QML_ELEMENT`/
  `QML_SINGLETON`/`QML_UNCREATABLE`/`QML_INTERFACE`; статус QXlsx 1.5.0 под 5.11 —
  открытый вопрос.
- **F**: `pdfexporter.h/.cpp`, `pdfexporterdispatcher.h/.cpp`, `exportdispatcher.h/.cpp`
  — мёртвый код вне сборки, не требует Qt5-правок.

---

## 3. C++ backend (core/utils/serial/storage/daemon)

Область: `fs_service/src/{core,utils,services/serial,services/storage}` и
`fs_service_daemon/src/{core,serial}`. Полностью прочитаны все протоколы
(`protocol102/212/si3k`), `SerialManager`/`SerialProtocolDispatcher`/
`SerialTransport`/`DeviceStatus`, `LogRepository`/`LogProcessor`, `Settings`/
`AutostartManager`, `ApplicationContext`/`main.cpp`, `data_structures.h`, `logging.*`
— в обоих деревьях (fs_service и его daemon-сателлит).

### Важно: daemon — НЕ дубликат кода fs_service

`fs_service_daemon/src/serial/*` — самостоятельная, сильно урезанная параллельная
реализация (только handshake + смена скорости, ~30-60 строк на протокол против
сотен в основном приложении; poll-таймер живёт в `SerialProtocolDispatcher`, а не
`SerialManager`). Портировать нужно оба дерева независимо, находки одного не
переносятся автоматически на другое. Демон **не использует QML вообще** —
`QML_ELEMENT`-находки касаются только основного приложения.

| Файл | Строка/участок | Qt 6 | Qt 5 | Проблема | Категория | Предлагаемая замена |
|---|---|---|---|---|---|---|
| `applicationcontext.h:32-33`, `autostartmanager.h:21-22`, `serialprotocoldispatcher.h:42-43`, `devicestatus.h:59-60`, `si3ktablegateway.h:25-26`, `sdmanager.h:45-46`, `logrepository.h:25-26`, `reportmetadata.h:20-21` (8 классов) | `QML_ELEMENT`/`QML_SINGLETON` | Не существует в Qt 5.11 | Декларативная QML-регистрация отсутствует | D | **Хорошая новость**: для всех 8 классов в `applicationcontext.cpp` УЖЕ есть параллельная ручная регистрация (`qmlRegisterSingletonInstance(...)`, строки 330-338) — удаление макросов, вероятно, ничего не сломает, регистрация продолжит работать через уже существующий ручной путь. Требует подтверждения сборкой, но риск ниже, чем предполагалось |
| `si3ktablehandler.h:15-16` | `QML_ELEMENT`/`QML_SINGLETON` на `Si3kRangeTableHandler` | Не существует | Единственный класс из всех найденных, где **ручной регистрации нет** — объект живёт в worker-потоке, доступ только через `Si3kTableGateway` | D | Нужно подтвердить (силами QML-агента/вручную), что этот тип нигде не используется как самостоятельный QML-тип напрямую из `.qml` — если используется, нужна отдельная ручная регистрация; если нет — макросы можно просто убрать |
| `data_structures.h:9,46,68,83,97` (`Data::LogPoint`, `TableIntervals::RangeTableEntry`, `TableViolations::ViolationCounters`, `Sensors::ReadingType`, `Device::DeviceState`) | `Q_NAMESPACE QML_ELEMENT` на структурах/enum'ах, передаваемых через `Qt::QueuedConnection` между потоками (worker thread SerialManager → GUI thread) | Не существует в Qt5.11 | **Не найдено ни одного явного `Q_DECLARE_METATYPE`/`qRegisterMetaType`** для этих типов в проверенном коде — похоже, метатип-регистрация сейчас происходит неявно как побочный эффект `QML_ELEMENT`/генерируемого qmltyperegistrar-кода | **D — САМАЯ ОПАСНАЯ НАХОДКА АУДИТА** | См. [QUESTION #005](#question-005) — без явной регистрации симптом (пропавшие кросс-поточные сигналы) может не проявиться при компиляции, только в рантайме под реальным устройством |
| `main.cpp:6` (`#include <QtQmlIntegration/qqmlintegration.h>`), `applicationcontext.h:5` (`#include <QtQmlCore/QtQmlCore>`), `logrepository.h:6`, `reportmetadata.h:6` (`#include <QtQml/qqmlregistration.h>`) | Qt6-only подмодули (`QtQmlIntegration`, `QtQmlCore`) и заголовок `qqmlregistration.h` | Физически отсутствуют в Qt5.11 (не просто deprecated — файлов нет) | `fatal error` при компиляции | B (в рамках D выше) | Убрать вместе с макросами; `QtQmlCore` → `QtQml/QtQml` (уже используется в других файлах этого же scope, например `autostartmanager.h:6`) |
| `main.cpp:15` | `Q_IMPORT_QML_PLUGIN(fs_service_UIPlugin)` | Макрос статической регистрации QML-плагина из системы `qt_add_qml_module` (Qt6.2+) | Нет прямого аналога — Qt5 использует `Q_IMPORT_PLUGIN(<ClassName>)`, но весь механизм генерации плагина через `qt_add_qml_module` в Qt5 не существует | D | Пересекается с build-system аудитом — требует пересмотра всей системы паковки QML-модуля, не только этой строки |
| `applicationcontext.cpp:322-323` | `engine.addImportPath("qrc:/qt/qml"); engine.loadFromModule("fs_service.UI", "Main");` | `QQmlApplicationEngine::loadFromModule()` — добавлен в Qt **6.5**, путь `qrc:/qt/qml` — соглашение `qt_add_qml_module` | Функция физически отсутствует в Qt5.11 | D | `engine.load(QUrl("qrc:/<путь к Main.qml>"))` с ручной раскладкой `.qrc`-ресурсов — меняет способ паковки UI-модуля, требует согласования (пересекается с #002/build-system) |
| `main.cpp:7,20` | `#include <QtWebEngineQuick/QtWebEngineQuick>` / `QtWebEngineQuick::initialize();` | Модуль/класс `QtWebEngineQuick` | Вероятно `#include <QtWebEngine/QtWebEngine>` + `QtWebEngine::initialize()` | Переименование модуля между Qt5/Qt6 | B / UNCLEAR | Совпадает с [QUESTION #001](#question-001) — уже открыт |
| `serialtransport.cpp:37` | `connect(m_serialPort, &QSerialPort::errorOccurred, ...)` | `errorOccurred` добавлен в Qt 5.15 | Не существует в 5.11 — только `QSerialPort::error(QSerialPort::SerialPortError)` | Прямое использование Qt6-only сигнала | B | `connect(m_serialPort, QOverload<QSerialPort::SerialPortError>::of(&QSerialPort::error), this, &SerialTransport::onPortError);` |
| `fs_service_daemon/src/serial/serialmanager.cpp:54` | То же | То же | То же, в независимой копии демона | B | Тот же фикс, отдельно в дереве демона |
| `serialtransport.h:52`, `.cpp:16,217` | `SerialTransport::errorOccurred(...)` — собственный сигнал класса, случайно одноимённый с `QSerialPort::errorOccurred` | Не путать — не `QSerialPort`'s сигнал | Работает без изменений | A (ложное совпадение имени) | Без изменений — отмечено во избежание путаницы при грепе |
| Весь scope (grep, обе кодовые базы) | — | `Qt::SingleShotConnection`, `QRandomGenerator`, `QStringView`, `QVariant::type()`/`typeId()`/`userType()`/`metaType()`, `QRegularExpression`/`QRegExp`, `std::optional`/`std::variant`+Qt-хелперы, `QUtf8StringView`/`QAnyStringView`/`qxpfunctional` | Не найдено ни одного вхождения | — | — | Изменений не требуется |
| `sdlogextractor.cpp:7,22,31,47`, `sdtimestampresolver.cpp:36` | `qsizetype` как явный тип | Typedef, существует с Qt 5.10 | Доступен в Qt5.11, но `QByteArray::size()` в Qt5 возвращает `int` — смешение безопасно (widening) | A (с оговоркой) | Изменений не требуется для компиляции |
| Повсеместно (`logrepository.h`, `data_structures.h`, `tablemodelintervals.h` и др.) | `QVector<T>` | В Qt5 — самостоятельный класс (не алиас `QList`) | Никакого unified-QList/QVector поведения не обнаружено | A | Изменений не требуется — `QVector` нативен в Qt5 |
| Все `QMetaObject::invokeMethod(...)` вызовы с лямбдами/функторами/указателями на методы (десятки мест в `applicationcontext.cpp`, `serialmanager.cpp`, `serialprotocoldispatcher.cpp`, `devicestatus.cpp`, `si3ktablegateway.cpp`, `sdmanager.cpp`) | Функторный/лямбда-стиль `invokeMethod` | Поддерживается с Qt 5.10 (functor-overload) | Нет проблемы | A | Изменений не требуется |
| Протоколы (`protocol102/212/si3k.cpp/.h`, `abstractserialprotocol.h`) целиком, `logging.h/.cpp`, `version.h.in` | Чистая битовая/протокольная логика, `QtEndian`, `QDateTime`, `spdlog`, `QDir`/`QStandardPaths` | Ничего Qt6-специфичного | Совместимо | A | Без изменений |
| `fs_service_daemon/CMakeLists.txt:7` | `find_package(Qt6 REQUIRED COMPONENTS Core SerialPort Gui)` | Простой набор, без QML/WebEngine | Прямой Qt5-эквивалент есть | Демон не использует QML — подтверждает изоляцию QML_ELEMENT-находок в основном дереве | A | Компоненты переносятся напрямую (`Qt5::Core`/`SerialPort`/`Gui`) |

### Сводка по категориям (C++ backend)

- **A**: вся протокольная логика (102/212/si3k), `logging`, `QMetaObject::invokeMethod`
  во всех формах, `QVector`, `qsizetype`, daemon'а CMake-компоненты, отсутствие
  `QRandomGenerator`/`QStringView`/`QRegularExpression`/`std::optional`+Qt-хелперов
  во всём scope.
- **B**: `QSerialPort::errorOccurred` → `error()` (2 места, оба дерева), Qt6-only
  заголовки/подмодули (`QtQmlCore`, `qqmlregistration.h`).
- **D**: 8 классов с уже существующей ручной QML-регистрацией (низкий риск) + 1 класс
  (`Si3kRangeTableHandler`) без неё (нужна проверка); **метатип-регистрация для
  кросс-поточных структур/enum'ов — самая опасная находка, см. [QUESTION #005](#question-005)**;
  `Q_IMPORT_QML_PLUGIN`/`loadFromModule`/`addImportPath("qrc:/qt/qml")` — упаковка
  QML-модуля целиком, пересекается с build-system аудитом и [QUESTION #002](#question-002).
- **F**: daemon — независимая, архитектурно урezанная копия serial-стека, портировать
  отдельно, не унифицировать деревья.

---

## 4. Build system (CMake)

Прочитаны полностью: корневой `CMakeLists.txt`, все подкаталоги (`src/core`,
`src/utils`, `src/services`, `src/services/serial`, `src/services/reports`,
`src/services/storage`, `src/ui`, `tests`), `fs_service_daemon/CMakeLists.txt`, плюс
вспомогательно `QXlsx/CMakeLists.txt` и `spdlog/CMakeLists.txt`.

| Файл | Строка/участок | Qt 6 | Qt 5 | Проблема | Категория | Предлагаемая замена |
|---|---|---|---|---|---|---|
| `CMakeLists.txt:16` | `find_package(Qt6 6.10 REQUIRED COMPONENTS Quick QuickControls2 Qml Core PrintSupport SerialPort Gui WebEngineQuick Multimedia WebChannel Sql GuiPrivate)` | Пакет `Qt6` | Пакет `Qt5`, версия 5.11 | Имя пакета/версия/состав | B | `find_package(Qt5 5.11 REQUIRED COMPONENTS ...)`, компонент `WebEngineQuick` — см. [QUESTION #001](#question-001) (та же неопределённость, что и в §1) |
| `CMakeLists.txt:16`, компонент `GuiPrivate` | Приватный (недокументированный) Gui-модуль | Доступность как отдельного CMake-компонента в Qt5.11/Astra не подтверждена | **grep по всему `src/` не находит ни одного `_p.h`/`qpa/`-инклюда** — компонент выглядит неиспользуемым уже сейчас | UNCLEAR → вероятно A | Проверить перед удалением (не убирать самостоятельно без подтверждения, что оно действительно нигде не требуется) |
| `CMakeLists.txt:18`, `fs_service_daemon/CMakeLists.txt:9` | `qt_standard_project_setup(REQUIRES 6.10)` | Qt6-only, попутно **неявно устанавливает `CMAKE_CXX_STANDARD 17`**, если он ещё не задан — grep подтверждает: явного `set(CMAKE_CXX_STANDARD 17)` **нигде в проекте нет** | Нет аналога | При удалении этой команды пропадает единственный источник C++17 — стандарт молча упадёт до компиляторного default, что прямо нарушает правило проекта "не менять C++ standard молча" | **D** | Обязательно добавить `set(CMAKE_CXX_STANDARD 17)` явно в оба файла как часть замены — это не новое решение, а восстановление уже фактического текущего поведения explicit-ом |
| `CMakeLists.txt:141`, `tests/CMakeLists.txt:3,19`, `fs_service_daemon/CMakeLists.txt:24` | `qt_add_executable(...)` (4 вызова) | Qt6-only обёртка над `add_executable` | Проект не использует специфичных для неё опций (`MANUAL_FINALIZATION` и т.п.) | Чисто механическая замена | B | `add_executable(...)` во всех 4 местах |
| `CMakeLists.txt:28`, `fs_service_daemon/CMakeLists.txt:16` | `${Qt6_DIR}` | Переменная от `find_package(Qt6 ...)` | `${Qt5_DIR}` при `find_package(Qt5 ...)` | Имя переменной | B | Переименовать в обоих файлах |
| `CMakeLists.txt:199-204` | `${Qt6Core_INCLUDE_DIRS}` и ещё 3 аналогичные | Префикс `Qt6` | Префикс `Qt5` | Имя переменной | B | Переименовать все 4 |
| Все `target_link_libraries` (20 вхождений, все файлы) | `Qt6::<Module>` | `Qt5::<Module>` | Префикс таргета | B | Механическая замена во всех 20 местах |
| `src/utils/CMakeLists.txt:23-25` | Смешение `Qt6::Core` и безверсионного `Qt::Qml` в одном вызове | Наличие versionless-алиасов (`Qt::Module`, без цифры) в CMake-конфигах именно Qt **5.11** (2018) не подтверждено — техника вводилась позже | UNCLEAR | UNCLEAR | Если алиас недоступен в 5.11 — заменить на явный `Qt5::Qml` |
| `src/ui/CMakeLists.txt:6-56` | `qt_add_qml_module(ui URI fs_service.UI VERSION 1.0 OUTPUT_DIRECTORY ... QML_FILES <44 файла>)` | Автогенерирует `qmldir`, встраивает ресурсы, создаёт вспомогательный таргет `uiplugin` | Нет аналога | **Ключевое архитектурное решение build-системы.** Важное уточнение: `grep` по `src/ui` не находит НИ ОДНОГО `QML_ELEMENT`/`QML_SINGLETON` в `.h`/`.cpp` этого каталога — модуль `ui` регистрирует только `.qml`-компоненты (включая один singleton `AppTheme.qml` через `QT_QML_SINGLETON_TYPE`), не C++-типы (C++-синглтоны типа `LogRepository`/`DeviceStatus` регистрируются отдельно, вручную, в `ApplicationContext` — см. §3) | **D** | Рукописный `qmldir` (перечисляющий все компоненты + `singleton AppTheme 1.0 AppTheme.qml`) + традиционный `.qrc`, встраивающий `qmldir` и все `.qml`-файлы под тем же URI — **без необходимости в C++ `qmlRegisterType`-вызовах для этого конкретного модуля**, так как регистрируются только QML-компоненты. Требует согласования по структуре (сколько `.qrc`-файлов, как называть) |
| `src/ui/CMakeLists.txt:4` | `set_source_files_properties(qml/AppTheme.qml PROPERTIES QT_QML_SINGLETON_TYPE true)` | Работает в связке с `qt_add_qml_module` | Без него ни на что не влияет — синглтон в Qt5 объявляется строкой `singleton AppTheme 1.0 AppTheme.qml` прямо в рукописном `qmldir` | Часть той же проблемы, что выше | D (часть той же задачи) | Решается вместе с `qmldir`-заменой |
| `src/ui/CMakeLists.txt:122` | `target_link_libraries(ui PUBLIC uiplugin ...)` — таргет `uiplugin` нигде явно не создаётся, это побочный продукт `qt_add_qml_module` (`<backing-target>plugin`) | Автогенерируется | Не существует в Qt5 | Скрытая зависимость от той же команды | D (часть той же задачи) | При ручной схеме эта строка, вероятно, просто исчезает — уточнить при реализации, не факт, что отдельный "plugin"-таргет вообще нужен при статической линковке |
| `src/ui/CMakeLists.txt` (5 вызовов `qt_add_resources(ui "<name>" PREFIX "/" FILES ...)`) | Target-based сигнатура, генерирует `.qrc`-содержимое "на лету" из списка `FILES` | Qt5 имеет только `qt5_add_resources(<outfiles-var> <file.qrc>...)` — принимает готовые `.qrc`, **не поддерживает** target-based вызов и генерацию на лету | Сигнатуры несовместимы, не механическая замена | **D** | Написать реальные `.qrc`-файлы вручную (те же пути/`PREFIX "/"`, что и сейчас) + `qt5_add_resources(UI_RESOURCES sound.qrc chart.qrc shader.qrc font.qrc icon.qrc)`, добавить `${UI_RESOURCES}` в исходники таргета `ui`. Решается в связке с `qmldir`-заменой выше — вероятно, тот же набор `.qrc`-файлов |
| `src/ui/CMakeLists.txt:107-109` (`if(EXISTS .../icon.png)`) | Специфика нового `qt_add_resources()` — файл должен существовать на момент **configure** | Похожая семантика при рукописном `.qrc` (CMake не отслеживает новые файлы без `CONFIGURE_DEPENDS`) | Похоже, но зависит от выбранной схемы | C | Уточнить после решения по замене `qt_add_resources` |
| `src/ui/shaders/*.frag.qsb` (в `qt_add_resources(ui "shader_resources" ...)`) | `.qsb` — бинарный формат "Qt Shader Baker", часть RHI-конвейера **Qt6 Quick** (кросс-бэкендная компиляция шейдеров) | В Qt5 Quick рендерится через классический OpenGL-конвейер — формата `.qsb`/инструмента `qsb` **не существует** | Содержимое ресурса нерабочее под Qt5 в текущем виде | **D/F** — новая находка, требует отдельного решения на уровне QML (`ShaderEffect`), не только CMake | Эффекты, использующие эти `.qsb`-шейдеры, нужно переписать под классический GLSL-путь Qt5 Quick — вне рамок чисто build-системного аудита, зафиксировано здесь как источник |
| Корневой `CMakeLists.txt:85-97`, `reports/CMakeLists.txt:53` | `FetchContent_Declare(QXlsx ... GIT_TAG v1.5.0)` + `QXlsx::QXlsx` | — | **Подтверждено**: `QXlsx/CMakeLists.txt` сам делает `find_package(QT NAMES Qt6 Qt5 COMPONENTS Core Gui REQUIRED)` и явно ветвится по `QT_VERSION_MAJOR` (C++17 для Qt6 / C++11 для Qt5, через собственную `CACHE`-переменную — не конфликтует с C++17 самого `fs_service`) | CMake-интеграция QXlsx с Qt5 подтверждена работающей | **A** (уровень CMake) | Изменений не требуется. **Уточняет [QUESTION #004](#question-004)**: вопрос об API-совместимости под конкретно 5.11 остаётся открытым, но интеграция на уровне сборки — не проблема |
| Корневой `CMakeLists.txt:77-83` | `FetchContent_Declare(spdlog ...)` | — | Подтверждено: `spdlog/CMakeLists.txt` не содержит ни одного упоминания Qt | Полностью Qt-независим | A | Без изменений |
| `tests/CMakeLists.txt:1` | `find_package(Qt6 REQUIRED COMPONENTS Test)` | — | `find_package(Qt5 REQUIRED COMPONENTS Test)` + `Qt5::Test` | Имя пакета | B | Механическая замена |
| `cmake_minimum_required(VERSION 3.16)` (оба файла), RPATH/`OUTPUT_NAME`/`install()`-логика, `configure_file()` для `version.h.in`/`version.rc.in`, `src/services/CMakeLists.txt` (чистый INTERFACE-таргет), платформенная линковка `ws2_32` | — | — | Ничего Qt6-специфичного, кроме уже отмеченных переменных (`Qt6_DIR` и т.п.) | Совместимо | A | Без изменений |

### Сводка (build system)

- **A**: CMake ≥3.16 достаточно; RPATH/install/configure_file логика; QXlsx и spdlog
  FetchContent-интеграция на уровне сборки; `GuiPrivate` вероятно не нужен (требует
  подтверждения, не удалять самостоятельно).
- **B**: все 20 `Qt6::` → `Qt5::`, 4 `qt_add_executable` → `add_executable`,
  переменные `Qt6_DIR`/`Qt6*_INCLUDE_DIRS` → `Qt5...`, пакет `Qt6`→`Qt5` в двух
  `find_package` вызовах.
- **C**: семантика `if(EXISTS ...)` guard'а при переходе на рукописный `.qrc`.
- **D**: `qt_standard_project_setup()` (включая скрытую зависимость C++17 —
  обязательно восстановить явно); `qt_add_qml_module()` + `set_source_files_
  properties(QT_QML_SINGLETON_TYPE)` + таргет `uiplugin` (одно связанное решение,
  упрощено тем, что в `src/ui` нет C++-типов для регистрации); 5×
  `qt_add_resources()` (target-based) → рукописные `.qrc` + `qt5_add_resources()`;
  **`.qsb`-шейдеры — новая находка, нет Qt5-эквивалента вообще**, отдельное решение
  на уровне QML-эффектов.
- **F**: `.qsb`/RHI зависимость шейдерного конвейера от Qt6 Quick — платформенно/
  архитектурно значимо, не только формат ресурса.

---

<!-- Раздел 5 (QML/UI) добавляется по завершении соответствующего агента. -->

## Открытые вопросы (Этап 33)

### [QUESTION #001]

**Что:** Порядок и сам факт необходимости вызова, эквивалентного Qt6
`QtWebEngineQuick::initialize()`, до конструирования `QApplication` в Qt5.11.

**Почему возник вопрос:** `src/core/main.cpp` вызывает `QtWebEngineQuick::initialize()`
на строке 20, до `QApplication a(argc, argv)` на строке 36 — это обязательное
требование Qt6 WebEngine. Неизвестно, существовал ли в Qt5.11-эру WebEngine
аналогичный явный вызов под тем же или другим именем, и какие
`Qt::AA_ShareOpenGLContexts`-подобные атрибуты приложения требовались вместо/вместе
с ним.

**Qt 6:** `#include <QtWebEngineQuick/QtWebEngineQuick>` + `QtWebEngineQuick::initialize();` перед `QApplication`.

**Qt 5:** Неизвестно — предположительно `#include <QtWebEngine/QtWebEngine>` +
`QtWebEngine::initialize()`, но не подтверждено по реальным заголовкам Qt 5.11.

**Предлагаемый вариант:** Проверить непосредственно по заголовкам/документации
целевого Qt5.11 (`qtwebengine5-dev` на Astra Linux) перед изменением этого файла —
ошибка здесь напрямую ломает единственный на данный момент способ отображения
графиков в приложении (WebEngineView + Chart.js).

**Почему:** Неверная инициализация WebEngine — один из немногих найденных рисков,
который может привести не к отличию в поведении, а к полному отказу конкретной
подсистемы (падение или пустой экран графика).

**Риск:** HIGH — единственная точка отображения интерактивного графика и PDF-чартов
завязана на эту инициализацию.

**Что произойдёт, если ничего не менять:** Сборка, скорее всего, не пройдёт (класс
`QtWebEngineQuick` не существует в Qt5), либо, при угадывании неверной замены —
приложение может падать при старте или график будет не виден без явной ошибки.

### [QUESTION #002] — обновлено после завершения C++ backend и build-system аудитов

**Что:** Классы, зарегистрированные в QML через декларативные макросы `QML_ELEMENT`/
`QML_SINGLETON`/`QML_UNCREATABLE`/`QML_INTERFACE` (и `#include <QtQml/
qqmlregistration.h>`), нужно перевести на ручную регистрацию — сам механизм
декларативной регистрации отсутствует в Qt 5.11 (появился в Qt 5.15, полноценно
для CMake — в Qt 6.2). Плюс сопутствующая замена `qt_add_qml_module()` (CMake),
`Q_IMPORT_QML_PLUGIN`, `engine.loadFromModule()`/`addImportPath("qrc:/qt/qml")`
(все — `main.cpp`/`applicationcontext.cpp`) — это одна связанная архитектурная
задача "как в целом устроена QML-регистрация в Qt5-версии", не россыпь несвязанных
правок.

**Итоговая картина после всех 4 завершённых аудитов (§1-4):**
- **14 классов** с `QML_ELEMENT`/`QML_SINGLETON`/`QML_UNCREATABLE`/`QML_INTERFACE`:
  `AbstractPdfExporter`, `AbstractExportTable`, `ChartExportBridge`, `DataBridge`,
  `ExporterSignalProxy`, `ReportMetadata` (§2, reports); `ApplicationContext`,
  `AutostartManager`, `SerialProtocolDispatcher`, `DeviceStatus`,
  `Si3kTableGateway`, `SDManager`, `LogRepository`, `Si3kRangeTableHandler` (§3,
  backend). Плюс `Q_NAMESPACE QML_ELEMENT` на 5 типах данных
  (`Data::LogPoint`/`TableIntervals::RangeTableEntry`/`TableViolations::
  ViolationCounters`/`Sensors::ReadingType`/`Device::DeviceState`) — это отдельный,
  более опасный вопрос, см. [QUESTION #005](#question-005), не мешать с этим.
- **Хорошая новость**: для **13 из 14** классов в `applicationcontext.cpp` УЖЕ
  существует параллельная ручная регистрация (`qmlRegisterSingletonInstance(...)`,
  `qmlRegisterUncreatableMetaObject(...)`) — то есть проект уже частично устроен
  по Qt5-схеме, макросы, вероятно, избыточны поверх неё. Единственное исключение —
  **`Si3kRangeTableHandler`**, для которого ручной регистрации не найдено (нужно
  подтвердить, используется ли он как самостоятельный QML-тип вообще).
  `iexportdataprovider.h` в `reports/` (интерфейс) не проверен на предмет ручной
  регистрации — уточнить при реализации.
- **`src/ui`-модуль (44 `.qml`-файла) НЕ использует `QML_ELEMENT`/`QML_SINGLETON`
  вообще** (подтверждено grep в §4) — там регистрируются только сами `.qml`-
  компоненты через `qt_add_qml_module(... QML_FILES ...)`, включая один QML-
  синглтон `AppTheme.qml` (`QT_QML_SINGLETON_TYPE`). Это не требует
  `qmlRegisterType`-вызовов в Qt5-варианте вообще — только рукописный `qmldir` +
  `.qrc`.

**Qt 6:** `QML_ELEMENT`/`QML_SINGLETON` в заголовке C++-класса + `qt_add_qml_module()`
в CMake для `.qml`-компонентов + `Q_IMPORT_QML_PLUGIN` + `engine.loadFromModule()`
— всё вместе автоматически генерирует регистрацию и паковку.

**Qt 5:** Нет ни одного из этих механизмов. Классический подход:
1. Для 13 backend-классов — параллельная ручная регистрация уже есть, просто
   убрать макросы/инклюды и проверить, что регистрация в `applicationcontext.cpp`
   действительно покрывает всё, что раньше давал макрос (имя URI/версия совпадают).
2. Для `Si3kRangeTableHandler` — добавить `qmlRegisterType<T>(...)`, если
   подтвердится, что он используется из QML напрямую.
3. Для `src/ui`'s 44 `.qml`-файлов — рукописный `qmldir` (+ `singleton AppTheme
   1.0 AppTheme.qml`) + традиционный `.qrc` вместо `qt_add_qml_module`/
   `qt_add_resources`.
4. `Q_IMPORT_QML_PLUGIN(fs_service_UIPlugin)` — убрать (нет Qt5-аналога при
   ручной `.qrc`-схеме, сам плагин-таргет `uiplugin` в этой схеме, вероятно, не
   нужен).
5. `engine.loadFromModule("fs_service.UI", "Main")` → `engine.load(QUrl("qrc:/
   <путь к Main.qml>"))`.

**Предлагаемый вариант:** Реализовать все 5 пунктов выше как один согласованный
пакет изменений (не по отдельности) — они логически одна задача "перевести
QML-модуль на Qt5-схему регистрации/паковки", и рассогласование между ними
(например, разные URI-версии) — main источник риска.

**Почему это соответствует существующему поведению:** Конечный результат для QML
идентичен — те же типы под теми же именами/URI доступны из тех же import'ов.
Меняется только *механизм* регистрации и паковки, не архитектура классов и не их
доступность.

**Риск:** LOW для 13 backend-классов (ручная регистрация уже есть как образец),
MEDIUM для `Si3kRangeTableHandler` (нужно подтвердить область использования) и для
`.qrc`/`qmldir`-схемы UI-модуля (больше нового кода, легче ошибиться в путях/URI).

**Что произойдёт, если ничего не менять:** Проект не скомпилируется под Qt5.11
вообще — первая же ошибка `fatal error: QtQml/qqmlregistration.h: No such file or
directory`, а `qt_add_qml_module`/`qt_add_resources` в этой сигнатуре не
распознаются Qt5-версией CMake-интеграции.

---

### [QUESTION #006]

**Что:** `src/ui/shaders/*.frag.qsb` — скомпилированные шейдеры в формате Qt Shader
Baker (`.qsb`), встраиваемые как ресурсы через `qt_add_resources(ui
"shader_resources" ...)`.

**Почему возник вопрос:** `.qsb` — бинарный, кросс-бэкендный формат, часть RHI
(Rendering Hardware Interface) конвейера **Qt6** Quick, компилируется утилитой
`qsb` (см. `src/ui/shaders/compile_shaders.sh`) из `.frag`-исходников в форму,
которую RHI разворачивает в GLSL/HLSL/MSL/... в зависимости от бэкенда. **В Qt5
Quick рендерится через классический прямой OpenGL-конвейер** — формата `.qsb` и
инструмента `qsb` не существует вообще. Встроить эти файлы как ресурсы в Qt5-сборку
можно, но они будут нерабочими для любого `ShaderEffect`, который их использует.

**Qt 6:** `.frag` → (утилита `qsb`) → `.qsb` → `ShaderEffect`/RHI разворачивает под
нужный бэкенд рендеринга.

**Qt 5:** Нет формата `.qsb`. `ShaderEffect` в Qt5 Quick принимает исходный GLSL
напрямую (через `fragmentShader`/`vertexShader` property со строкой GLSL-кода, до
Qt5.8, либо `ShaderEffect.fragmentShader: "qrc:/path/to/shader.frag"` с обычным
`.frag`-файлом в более поздних 5.x).

**Предлагаемый вариант:** Не могу предложить без обнаружения конкретного `.qml`-
файла(ов), использующих эти `.qsb`-шейдеры через `ShaderEffect` — QML/UI-аудит
(ещё выполняется) должен найти точки использования. После этого: либо (а)
использовать исходный `.frag`-файл напрямую (если он всё ещё есть рядом с `.qsb` в
`src/ui/shaders/`), либо (б), если эффект тривиален, найти встроенный Qt5 Quick
аналог (`Behavior`/`OpacityMask`/готовые QML-эффекты без кастомного шейдера).

**Почему это важно:** Затрагивает визуальные эффекты приложения — если оставить
как есть, эффект будет либо не работать, либо (если Qt5 попытается интерпретировать
`.qsb` как обычный текст шейдера) вызвать ошибку компиляции шейдера в рантайме.

**Риск:** MEDIUM — зависит от того, насколько визуально значим конкретный эффект
(неизвестно без QML/UI-аудита).

**Что произойдёт, если ничего не менять:** Соответствующий визуальный эффект,
скорее всего, не будет отображаться или вызовет предупреждение/ошибку в логе Qt5
Quick при попытке загрузить `.qsb` как обычный шейдер.

---

### [QUESTION #003]

**Что:** `PdfExporterSi3k::createPdf()` вызывает `QPdfWriter::addFileAttachment(...)`
для вложения XLSX-таблицы прямо в PDF-отчёт СИ3-К.

**Почему возник вопрос:** Этот метод `QPdfWriter` появился только в Qt 5.15 —
**отсутствует в Qt 5.11** полностью, прямого эквивалента в Qt5.11 API нет.

**Qt 6:** `m_writer.addFileAttachment("temperature_report_si3k.xlsx", file.readAll());`

**Qt 5 (5.11):** Функциональности вложения файлов в PDF через `QPdfWriter` не
существует.

**Предлагаемый вариант:** Два варианта, оба требуют решения, не мехническая замена:
1. Убрать вложение xlsx в PDF для Qt5-сборки — таблица всё равно генерируется
   отдельным файлом (`ExportTableSi3k`), просто не встраивается внутрь PDF.
2. Реализовать вложение вручную низкоуровневой пост-обработкой готового PDF
   (сторонняя библиотека или прямая работа с PDF-объектами) — значительно больше
   работы и риска для минорной функции.

**Почему это безопасно (вариант 1):** Сам факт наличия xlsx-файла с данными не
теряется — теряется только "вшитость" файла именно внутрь PDF-контейнера,
второстепенное удобство, не основная функция отчёта.

**Риск:** LOW (вариант 1) / MEDIUM-HIGH (вариант 2, из-за сложности реализации).

**Что произойдёт, если ничего не менять:** Не скомпилируется — `addFileAttachment`
не существует в заголовках Qt 5.11.

---

### [QUESTION #004]

**Что:** Совместимость сторонней библиотеки **QXlsx v1.5.0** (генерация `.xlsx`
таблиц) конкретно с Qt 5.11.

**Почему возник вопрос:** Собственный `TestEnv.md` библиотеки перечисляет только
протестированные окружения **Qt 5.15** и **Qt 6.4.1** — Qt 5.11 в списке нет, с
явной оговоркой в документации библиотеки: "as the code is upgraded, old Qt may not
be supported". При этом `QXlsx/CMakeLists.txt` архитектурно поддерживает и Qt5, и
Qt6 (`find_package(QT NAMES Qt6 Qt5 ...)`), и публичный API, который реально
использует проект (`Document::write`, `mergeCells`, `setColumnWidth`, `CellRange`,
`saveAs`) не содержит ничего Qt6-специфичного в сигнатурах.

**Qt 6:** Текущая версия v1.5.0 подтверждённо работает (используется в проекте
сейчас).

**Qt 5:** Неизвестно для версии 5.11 конкретно — разрыв в 4 минорных релиза от
единственной протестированной версии Qt5 (5.15).

**Предлагаемый вариант:** Требуется одна из двух проверок до начала переноса кода
экспорта таблиц: (а) собрать QXlsx 1.5.0 непосредственно под Qt 5.11 как
изолированный spike-тест, либо (б) свериться с историей релизов/issues QXlsx на
GitHub на предмет минимально поддерживаемой версии Qt5 и известных багов под 5.11.

**Почему это важно:** Если QXlsx 1.5.0 не работает под 5.11, понадобится либо более
старая версия QXlsx (другой `GIT_TAG` в `FetchContent`), либо другая библиотека —
это меняет зависимость всего слоя генерации таблиц, а не одну строчку кода.

**Риск:** MEDIUM — низкая вероятность полной несовместимости (архитектура
библиотеки поддерживает обе ветки), но не исключена частичная (отдельные
edge-case функции).

**Что произойдёт, если ничего не менять:** Неизвестно без проверки — от "работает
без изменений" до "не собирается" или "собирается, но с runtime-багами в
отдельных функциях".

---

### [QUESTION #005] — САМАЯ ВЫСОКОРИСКОВАЯ НАХОДКА АУДИТА

**Что:** `src/utils/data_structures.h` регистрирует `Data::LogPoint`,
`TableIntervals::RangeTableEntry`, `TableViolations::ViolationCounters`,
`Sensors::ReadingType` (enum), `Device::DeviceState` (enum) через
`Q_NAMESPACE QML_ELEMENT`. Все эти типы передаются между потоками через
`Qt::QueuedConnection`-сигналы (`SerialManager` работает в отдельном `QThread`,
результаты уходят в GUI-поток) — например `QVector<Data::LogPoint>` в
`logDataReady`, `Sensors::ReadingType` в `measurementRead`, `Device::DeviceState` в
`deviceStateRead`. **Ни одного явного `Q_DECLARE_METATYPE`/`qRegisterMetaType` для
этих типов в проверенном коде не найдено.**

**Почему возник вопрос:** `Qt::QueuedConnection` требует, чтобы тип аргумента был
зарегистрирован в системе метатипов (`QMetaType`) — иначе Qt **не доставляет**
сигнал через очередь событий и выводит рантайм-предупреждение вида `QObject::
connect: Cannot queue arguments of type '...'`. Похоже, что сейчас эта регистрация
происходит неявно как побочный эффект `QML_ELEMENT`/генерируемого Qt6
qmltyperegistrar-кода. Если просто убрать `QML_ELEMENT` (как предлагается в
[QUESTION #002](#question-002)) без добавления явной регистрации — **кросс-поточная
доставка данных измерений/состояния устройства может тихо перестать работать**, и
это не будет ошибкой компиляции, только рантайм-предупреждением в логе, которое
легко пропустить.

**Qt 6:** Метатип-регистрация, судя по всему, обеспечивается автоматически через
`QML_ELEMENT`/`Q_NAMESPACE` + генерируемый код `qt_add_qml_module`.

**Qt 5:** Нужна явная регистрация — `Q_DECLARE_METATYPE(Data::LogPoint)` (и
аналогично для `RangeTableEntry`/`ViolationCounters`) плюс `qRegisterMetaType<...>()`
(включая `QVector<Data::LogPoint>` и другие используемые контейнерные обёртки) в
статической инициализации/начале `main()`, до того как соответствующие сигналы
могут быть испущены.

**Предлагаемый вариант:** При удалении `QML_ELEMENT` с этих 5 типов — одновременно
добавить явные `Q_DECLARE_METATYPE`/`qRegisterMetaType` вызовы для каждого типа и
каждого используемого контейнера над ним (`QVector<Data::LogPoint>` и т.д.),
собранные в одном месте (например, в начале `main()` рядом с
`qmlRegisterType`-вызовами).

**Почему это соответствует существующему поведению:** Восстанавливает ровно то,
что сейчас (предположительно) работает неявно — без этого шага поведение
изменится незаметно для компилятора, но заметно для пользователя (пропадающие
обновления графика/статуса).

**Риск:** **HIGH** — единственная находка всего аудита, которая может привести к
тихому, трудно диагностируемому регрессу в проде (реальное устройство, реальные
данные), а не к ошибке сборки.

**Что произойдёт, если ничего не менять:** Неизвестно без проверки на реальной
сборке — от "ничего не меняется" (если регистрация происходит каким-то другим,
неучтённым путём) до "данные измерений перестают доходить до GUI-потока молча".
Настоятельно рекомендую добавить явную регистрацию превентивно, не дожидаясь
проявления симптома.
