#ifndef RATECACHE_H
#define RATECACHE_H

#include <QDateTime>
#include <QString>

#include "ratetable.h"

// Результат чтения кэша: таблица курсов плюс сведения о сроке давности.
struct CachedRates
{
    RateTable table;
    QDateTime savedAt;
    qint64 ageSeconds = -1;
    bool valid = false;
    bool fresh = false;
    QString error;
};

// JSON-кэш курсов валют.
//
// Файл лежит в каталоге данных приложения и содержит объект
// {"savedAt": "<ISO-дата>", "table": { ...таблица курсов... }}.
// Срок давности — один час: свежий кэш используется при старте, устаревший
// помечается в интерфейсе и требует обновления. Запись идёт через QSaveFile,
// поэтому оборванная запись не портит предыдущий кэш.
class RateCache
{
public:
    explicit RateCache(const QString &fileName = QStringLiteral("rates_cache.json"));

    QString filePath() const { return m_filePath; }
    bool exists() const;

    CachedRates load() const;
    bool save(const RateTable &table, QString *error = nullptr);
    bool clear(QString *error = nullptr);

    static qint64 ttlSeconds() { return 3600; }
    static QString formatAge(qint64 seconds);
    static QString dataDirectory();

private:
    QString m_filePath;
};

#endif // RATECACHE_H
