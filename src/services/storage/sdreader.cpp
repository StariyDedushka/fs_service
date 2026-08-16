#include "sdreader.h"

SDReader::SDReader(UnifiedInfoStorage *storage, QObject *parent)
    : QObject(parent)
    , m_storage(storage) {

}

void SDReader::readLogs() {
    QString volume = findVolume(m_SdName);
    QDir dir(volume);
    QString dataFileName = findBinaryFile(volume);
    QFile dataFile(dataFileName);

    if(!dataFile.open(QIODevice::ReadOnly)) {
        Logger::logError("Couldn't open the sd card's data file");
        return;
    }

    QByteArray data = dataFile.readAll();
    auto logs = parseLogs(data);
    m_storage->setLogData(logs);
    m_file.close();
    emit readingFinished();
}

QString SDReader::findBinaryFile(const QString& volume) const {
    QDir dir(volume);
    if(!dir.exists()) {
        Logger::logError("Couldn't find the specified volume's file structure");
        return QString();
    }
    for(const auto& file : dir.entryList()) {
        Logger::logInfo(QString("Found file: " + file));
        if(file.contains("TH_Data.bin"))
            return dir.absoluteFilePath(file);
    }
    return QString();
}

QString SDReader::findVolume(const QString &targetName) const {
    const QList<QStorageInfo> volumes = QStorageInfo::mountedVolumes();

    for (const QStorageInfo &volume : volumes) {
        Logger::logInfo(QString("Found volume: " + volume.name()));
        if (volume.isValid() && volume.isReady()) {
            if (volume.name() == targetName) {
                return volume.rootPath();
            }
        }
    }
    return QString();
}

QVector<Data::LogPoint> SDReader::parseLogs(QByteArray &data)
{

    QVector<Data::LogPoint> logPoints;
    QByteArray cutData;

    if (data.isEmpty() || data.size() < 27) { // Минимальный размер: заголовок (21 + 16 бит) + хотя бы одна запись (6 байт)
        return logPoints;
    }

    data = data.mid(data.indexOf("212") + 986);

    // --- Извлечение базовой временной метки из заголовка блока ---
    uint8_t from = 21;

    // Копируем, так как selectBits модифицирует startBit
    uint8_t startBit = from;
    uint16_t DaysAfter2015 = selectBits(const_cast<QByteArray&>(data), startBit, 16, 0);
    uint16_t Minutes = selectBits(const_cast<QByteArray&>(data), startBit, 11, 0);

    // Базовая дата: 01.01.2015
    QDate baseDate(2015, 1, 1);
    QDate blockDate = baseDate.addDays(DaysAfter2015);

    // Базовое время
    QTime baseTime(0, 0, 0);
    QTime blockTime = baseTime.addSecs(Minutes * 60);

    // Время первой точки данных (на 1 минуту больше базового)
    QTime pointTime = blockTime.addSecs(60);
    QDateTime pointDateTime(blockDate, pointTime);

    // --- Парсинг записей данных ---
    for (int i = 0; i <= data.size() - 6; i += 6) {
        uint8_t flags = data[i] >> 4;
        bool flag1 = flags & 0x01;  // Запись данных
        bool flag2 = flags & 0x02;  // Служебная запись
        bool flag3 = flags & 0x04;
        bool flag4 = flags & 0x08;

        // Пропускаем служебные записи
        if (flag2 || flag3 || flag4) {
            continue;
        }

        // Обрабатываем только записи с флагом данных
        if (!flag1) {
            continue;
        }

        Data::LogPoint point;
        point.interpolated = false;
        point.invalid = false;

        // Извлечение битовых полей из 6-байтовой записи
        uint8_t bitPos = 4;  // Начинаем после флагов (4 бита)
        // is the device controlling temperature/humidity ranges?
        // UNUSED, checking the control status is moved to the serial manager class
        bool rangeControl = selectBits(const_cast<QByteArray&>(data), bitPos, 1, i);
        bitPos++;

        // Биты 5-15: внешняя температура (11 бит)
        int16_t tempOutRaw = selectBits(const_cast<QByteArray&>(data), bitPos, 11, i);

        // Обработка отрицательных значений
        if (tempOutRaw > 1023) {
            tempOutRaw |= 0xF800;  // Устанавливаем старшие 5 бит для отрицательного числа
        }

        // Биты 16-25: внешняя влажность (10 бит)
        uint16_t humidOutRaw = selectBits(const_cast<QByteArray&>(data), bitPos, 10, i);

        // Биты 26-36: внутренняя температура (11 бит)
        int16_t tempInRaw = selectBits(const_cast<QByteArray&>(data), bitPos, 11, i);

        if (tempInRaw > 1023) {
            tempInRaw |= 0xF800;
        }

        // Биты 37-46: внутренняя влажность (10 бит)
        uint16_t humidInRaw = selectBits(const_cast<QByteArray&>(data), bitPos, 10, i);

        // Заполнение структуры
        point.tempCOut = static_cast<float>(tempOutRaw) / 10.0f;
        point.humidityOut = static_cast<float>(humidOutRaw) / 10.0f;
        point.tempCIn = static_cast<float>(tempInRaw) / 10.0f;
        point.humidityIn = static_cast<float>(humidInRaw) / 10.0f;
        point.amount = 1;  // Одна запись

        // Временная метка
        point.timestamp = static_cast<quint64>(pointDateTime.toSecsSinceEpoch());

        logPoints.append(point);

        // Следующая точка будет через 60 секунд
        pointDateTime = pointDateTime.addSecs(60);
    }

    return logPoints;
}

uint16_t SDReader::selectBits(const QByteArray& data, uint8_t& startBit, uint8_t length, uint32_t iter) {
    uint16_t value = 0;
    for(int i = 0; i < length; ++i){
      uint32_t byteIndex = (startBit + i) / 8 + iter;
      uint8_t bitIndex = 7 - ((startBit + i) % 8);
      value <<= 1;
      value |= data[byteIndex] >> bitIndex & 0x01;
    }
    startBit += length;
    return value;
}