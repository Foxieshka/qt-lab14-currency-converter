#ifndef RATETABLE_H
#define RATETABLE_H

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QVector>

// Одна валюта: трёхбуквенный код, русское название и курс в рублях
// за одну единицу валюты (для рубля курс всегда равен 1).
struct CurrencyRate
{
    QString code;
    QString name;
    double rate = 0.0;

    bool isValid() const;
};

// Таблица курсов валют относительно рубля — модель данных приложения.
//
// Класс отвечает за сериализацию и десериализацию целиком: JSON собирается
// через QJsonObject/QJsonArray/QJsonDocument, XML пишется QXmlStreamWriter
// и разбирается потоковым QXmlStreamReader. Импорт всегда проверяет формат:
// маркер format, версию, непустой массив курсов, коды и положительные курсы.
class RateTable
{
public:
    RateTable() = default;

    static RateTable fromRates(const QVector<CurrencyRate> &rates,
                               const QString &source = QString(),
                               const QString &updatedIso = QString());

    bool isEmpty() const { return m_rates.isEmpty(); }
    int count() const { return m_rates.size(); }
    QVector<CurrencyRate> rates() const { return m_rates; }
    QString source() const { return m_source; }
    QString updatedIso() const { return m_updatedIso; }
    QString updatedText() const;

    const CurrencyRate *find(const QString &code) const;
    double rateFor(const QString &code) const;

    // Пересчитывает сумму из одной валюты в другую через рубль.
    // RUB считается базовой валютой с курсом 1, даже если её нет в файле.
    double convert(double amount, const QString &fromCode,
                   const QString &toCode, bool *ok = nullptr) const;

    // Убирает некорректные и повторяющиеся записи, ставит рубль первым,
    // затем популярные валюты, затем остальные по алфавиту.
    void normalize();

    QJsonObject toJsonObject() const;
    QByteArray toJsonDocument() const;
    QByteArray toXmlDocument() const;

    static bool fromJsonBytes(const QByteArray &data, RateTable *table,
                              QString *error);
    static bool fromJsonObject(const QJsonObject &root, RateTable *table,
                               QString *error);
    static bool fromXmlBytes(const QByteArray &data, RateTable *table,
                             QString *error);

    // Возвращает "json", "xml" или пустую строку, если содержимое
    // не похоже ни на один из поддерживаемых форматов.
    static QString detectFormat(const QByteArray &data);

    static QString formatName() { return QStringLiteral("currency-converter"); }
    static int formatVersion() { return 1; }

private:
    QVector<CurrencyRate> m_rates;
    QString m_source;
    QString m_updatedIso;
};

#endif // RATETABLE_H
