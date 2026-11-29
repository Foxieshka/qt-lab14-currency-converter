#include "ratecache.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

namespace {

const QString kSavedAtKey = QStringLiteral("savedAt");
const QString kTableKey = QStringLiteral("table");

} // namespace

RateCache::RateCache(const QString &fileName)
    : m_filePath(dataDirectory() + QLatin1Char('/') + fileName)
{
}

bool RateCache::exists() const
{
    return QFile::exists(m_filePath);
}

CachedRates RateCache::load() const
{
    CachedRates result;

    QFile file(m_filePath);
    if (!file.exists()) {
        result.error = QStringLiteral("файл кэша не найден");
        return result;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        result.error = QStringLiteral("не удалось открыть файл: %1").arg(file.errorString());
        return result;
    }
    const QByteArray payload = file.readAll();
    file.close();
    if (payload.trimmed().isEmpty()) {
        result.error = QStringLiteral("файл кэша пуст");
        return result;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        result.error = QStringLiteral("повреждённый JSON: %1 (смещение %2)")
                           .arg(parseError.errorString())
                           .arg(parseError.offset);
        return result;
    }

    const QJsonObject root = document.object();
    result.savedAt = QDateTime::fromString(root.value(kSavedAtKey).toString(), Qt::ISODate);
    if (!result.savedAt.isValid()) {
        result.error = QStringLiteral("в кэше нет корректной даты savedAt");
        return result;
    }

    QString tableError;
    RateTable table;
    if (!RateTable::fromJsonObject(root.value(kTableKey).toObject(), &table, &tableError)) {
        result.error = QStringLiteral("таблица курсов в кэше не читается: %1").arg(tableError);
        return result;
    }

    result.table = table;
    result.valid = true;
    const qint64 age = result.savedAt.secsTo(QDateTime::currentDateTime());
    result.ageSeconds = age < 0 ? 0 : age;
    result.fresh = result.ageSeconds <= ttlSeconds();
    return result;
}

bool RateCache::save(const RateTable &table, QString *error)
{
    QJsonObject root;
    root.insert(kSavedAtKey, QDateTime::currentDateTime().toString(Qt::ISODate));
    root.insert(kTableKey, table.toJsonObject());
    const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Indented);

    QSaveFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = QStringLiteral("не удалось открыть файл кэша: %1").arg(file.errorString());
        return false;
    }
    if (file.write(payload) != payload.size() || !file.commit()) {
        if (error)
            *error = QStringLiteral("не удалось записать файл кэша: %1").arg(file.errorString());
        return false;
    }
    return true;
}

bool RateCache::clear(QString *error)
{
    QFile file(m_filePath);
    if (!file.exists())
        return true;
    if (!file.remove()) {
        if (error)
            *error = QStringLiteral("не удалось удалить файл кэша: %1").arg(file.errorString());
        return false;
    }
    return true;
}

QString RateCache::formatAge(qint64 seconds)
{
    if (seconds < 0)
        return QStringLiteral("неизвестно");
    if (seconds < 60)
        return QStringLiteral("только что");
    const qint64 minutes = seconds / 60;
    if (minutes < 60)
        return QStringLiteral("%1 мин").arg(minutes);
    const qint64 hours = minutes / 60;
    const qint64 restMinutes = minutes % 60;
    if (hours < 24) {
        if (restMinutes == 0)
            return QStringLiteral("%1 ч").arg(hours);
        return QStringLiteral("%1 ч %2 мин").arg(hours).arg(restMinutes);
    }
    const qint64 days = hours / 24;
    const qint64 restHours = hours % 24;
    if (restHours == 0)
        return QStringLiteral("%1 сут").arg(days);
    return QStringLiteral("%1 сут %2 ч").arg(days).arg(restHours);
}

QString RateCache::dataDirectory()
{
    // Порядок выбора: переменная окружения для демонстрации и тестов,
    // затем штатный кроссплатформенный каталог QStandardPaths, затем
    // локальная папка data/ рядом с исполняемым файлом.
    QString dataDir = qEnvironmentVariable("APP_DATA_DIR");
    if (dataDir.isEmpty())
        dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dataDir.isEmpty() || !QDir().mkpath(dataDir)) {
        dataDir = QCoreApplication::applicationDirPath() + QStringLiteral("/data");
        QDir().mkpath(dataDir);
        qWarning() << "[DATA] fallback на локальный каталог:" << dataDir;
    }
    return dataDir;
}
