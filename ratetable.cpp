#include "ratetable.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonParseError>
#include <QJsonDocument>
#include <QJsonValue>
#include <QSet>
#include <QStringList>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include <algorithm>

namespace {

const QString kFormatKey = QStringLiteral("format");
const QString kVersionKey = QStringLiteral("version");
const QString kBaseKey = QStringLiteral("base");
const QString kSourceKey = QStringLiteral("source");
const QString kDateKey = QStringLiteral("date");
const QString kExportedKey = QStringLiteral("exportedAt");
const QString kCountKey = QStringLiteral("count");
const QString kRatesKey = QStringLiteral("rates");
const QString kCodeKey = QStringLiteral("code");
const QString kNameKey = QStringLiteral("name");
const QString kRateKey = QStringLiteral("rate");
const QString kValueKey = QStringLiteral("value");

// Популярные валюты показываются сразу после рубля, остальные — по алфавиту.
const QStringList &preferredOrder()
{
    static const QStringList order = {
        QStringLiteral("RUB"), QStringLiteral("USD"), QStringLiteral("EUR"),
        QStringLiteral("GBP"), QStringLiteral("CNY"), QStringLiteral("JPY"),
        QStringLiteral("KZT"), QStringLiteral("TRY"), QStringLiteral("UAH"),
        QStringLiteral("BYN")
    };
    return order;
}

int preferredRank(const QString &code)
{
    const int index = preferredOrder().indexOf(code);
    return index < 0 ? preferredOrder().size() : index;
}

bool hasUtf8Bom(const QByteArray &data)
{
    return data.size() >= 3
           && static_cast<unsigned char>(data.at(0)) == 0xEF
           && static_cast<unsigned char>(data.at(1)) == 0xBB
           && static_cast<unsigned char>(data.at(2)) == 0xBF;
}

QByteArray withoutBom(const QByteArray &data)
{
    return hasUtf8Bom(data) ? data.mid(3) : data;
}

} // namespace

bool CurrencyRate::isValid() const
{
    // NaN и бесконечность отсекаются сравнениями: оба условия для них ложны.
    return !code.trimmed().isEmpty() && rate > 0.0 && rate < 1.0e12;
}

RateTable RateTable::fromRates(const QVector<CurrencyRate> &rates,
                               const QString &source,
                               const QString &updatedIso)
{
    RateTable table;
    table.m_rates = rates;
    table.m_source = source;
    table.m_updatedIso = updatedIso;
    table.normalize();
    return table;
}

QString RateTable::updatedText() const
{
    const QDateTime dateTime = QDateTime::fromString(m_updatedIso, Qt::ISODate);
    if (!dateTime.isValid())
        return m_updatedIso;
    return dateTime.toLocalTime().toString(QStringLiteral("dd.MM.yyyy HH:mm"));
}

const CurrencyRate *RateTable::find(const QString &code) const
{
    const QString upper = code.trimmed().toUpper();
    for (const CurrencyRate &currency : m_rates) {
        if (currency.code == upper)
            return &currency;
    }
    return nullptr;
}

double RateTable::rateFor(const QString &code) const
{
    if (code.compare(QStringLiteral("RUB"), Qt::CaseInsensitive) == 0)
        return 1.0;
    const CurrencyRate *currency = find(code);
    return currency ? currency->rate : 0.0;
}

double RateTable::convert(double amount, const QString &fromCode,
                          const QString &toCode, bool *ok) const
{
    const double fromRate = rateFor(fromCode);
    const double toRate = rateFor(toCode);
    const bool valid = fromRate > 0.0 && toRate > 0.0 && amount >= 0.0;
    if (ok)
        *ok = valid;
    if (!valid)
        return 0.0;
    return amount * fromRate / toRate;
}

void RateTable::normalize()
{
    QVector<CurrencyRate> cleaned;
    QSet<QString> seen;
    for (CurrencyRate currency : m_rates) {
        currency.code = currency.code.trimmed().toUpper();
        if (!currency.isValid() || seen.contains(currency.code))
            continue;
        seen.insert(currency.code);
        if (currency.name.trimmed().isEmpty())
            currency.name = currency.code;
        else
            currency.name = currency.name.trimmed();
        cleaned.append(currency);
    }
    std::stable_sort(cleaned.begin(), cleaned.end(),
                     [](const CurrencyRate &left, const CurrencyRate &right) {
        const int leftRank = preferredRank(left.code);
        const int rightRank = preferredRank(right.code);
        if (leftRank != rightRank)
            return leftRank < rightRank;
        return left.code < right.code;
    });
    // Базой расчётов всегда выступает рубль: если его нет в исходных
    // данных (API ЦБ РФ перечисляет только иностранные валюты), строка
    // рубля добавляется, чтобы таблица и конвертер были полными.
    if (!seen.contains(QStringLiteral("RUB"))) {
        CurrencyRate ruble;
        ruble.code = QStringLiteral("RUB");
        ruble.name = QStringLiteral("Российский рубль");
        ruble.rate = 1.0;
        cleaned.prepend(ruble);
    }

    m_rates = cleaned;
}

QJsonObject RateTable::toJsonObject() const
{
    QJsonArray rates;
    for (const CurrencyRate &currency : m_rates) {
        QJsonObject item;
        item.insert(kCodeKey, currency.code);
        item.insert(kNameKey, currency.name);
        item.insert(kRateKey, currency.rate);
        rates.append(item);
    }

    QJsonObject root;
    root.insert(kFormatKey, formatName());
    root.insert(kVersionKey, formatVersion());
    root.insert(kBaseKey, QStringLiteral("RUB"));
    root.insert(kSourceKey, m_source);
    root.insert(kDateKey, m_updatedIso);
    root.insert(kExportedKey, QDateTime::currentDateTime().toString(Qt::ISODate));
    root.insert(kCountKey, m_rates.size());
    root.insert(kRatesKey, rates);
    return root;
}

QByteArray RateTable::toJsonDocument() const
{
    return QJsonDocument(toJsonObject()).toJson(QJsonDocument::Indented);
}

QByteArray RateTable::toXmlDocument() const
{
    QByteArray output;
    QXmlStreamWriter writer(&output);
    writer.setAutoFormatting(true);
    writer.setAutoFormattingIndent(2);
    writer.writeStartDocument();

    writer.writeStartElement(QStringLiteral("currencyRates"));
    writer.writeAttribute(kFormatKey, formatName());
    writer.writeAttribute(kVersionKey, QString::number(formatVersion()));
    writer.writeAttribute(kBaseKey, QStringLiteral("RUB"));
    writer.writeAttribute(kSourceKey, m_source);
    writer.writeAttribute(kDateKey, m_updatedIso);
    writer.writeAttribute(kExportedKey, QDateTime::currentDateTime().toString(Qt::ISODate));
    writer.writeAttribute(kCountKey, QString::number(m_rates.size()));

    for (const CurrencyRate &currency : m_rates) {
        writer.writeStartElement(QStringLiteral("rate"));
        writer.writeAttribute(kCodeKey, currency.code);
        writer.writeAttribute(kValueKey, QString::number(currency.rate, 'g', 12));
        writer.writeTextElement(kNameKey, currency.name);
        writer.writeEndElement(); // rate
    }

    writer.writeEndElement(); // currencyRates
    writer.writeEndDocument();
    return output;
}

bool RateTable::fromJsonBytes(const QByteArray &data, RateTable *table,
                              QString *error)
{
    if (!table)
        return false;
    const QByteArray payload = withoutBom(data).trimmed();
    if (payload.isEmpty()) {
        if (error)
            *error = QStringLiteral("Файл пуст: данных для импорта нет.");
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        if (error) {
            *error = QStringLiteral("Повреждённый JSON: %1 (смещение %2 байт).")
                         .arg(parseError.errorString())
                         .arg(parseError.offset);
        }
        return false;
    }
    if (!document.isObject()) {
        if (error)
            *error = QStringLiteral("Корень JSON должен быть объектом, а не массивом.");
        return false;
    }
    return fromJsonObject(document.object(), table, error);
}

bool RateTable::fromJsonObject(const QJsonObject &root, RateTable *table,
                               QString *error)
{
    if (!table)
        return false;

    const QString format = root.value(kFormatKey).toString();
    if (format != formatName()) {
        if (error) {
            *error = QStringLiteral("Неизвестный формат файла: поле format = «%1», "
                                    "ожидалось «%2».")
                         .arg(format.isEmpty() ? QStringLiteral("(нет)") : format,
                              formatName());
        }
        return false;
    }

    const int version = root.value(kVersionKey).toInt();
    if (version != formatVersion()) {
        if (error) {
            *error = QStringLiteral("Неподдерживаемая версия формата: %1 "
                                    "(поддерживается версия %2).")
                         .arg(version)
                         .arg(formatVersion());
        }
        return false;
    }

    const QJsonValue ratesValue = root.value(kRatesKey);
    if (!ratesValue.isArray()) {
        if (error)
            *error = QStringLiteral("Поле rates отсутствует или не является массивом.");
        return false;
    }

    const QJsonArray ratesArray = ratesValue.toArray();
    if (ratesArray.isEmpty()) {
        if (error)
            *error = QStringLiteral("Массив rates пуст: в файле нет ни одной валюты.");
        return false;
    }

    QVector<CurrencyRate> rates;
    QSet<QString> codes;
    int index = 0;
    for (const QJsonValue &value : ratesArray) {
        ++index;
        if (!value.isObject()) {
            if (error)
                *error = QStringLiteral("Элемент rates №%1 не является объектом.").arg(index);
            return false;
        }
        const QJsonObject item = value.toObject();
        CurrencyRate currency;
        currency.code = item.value(kCodeKey).toString().trimmed().toUpper();
        currency.name = item.value(kNameKey).toString().trimmed();
        const QJsonValue rateValue = item.value(kRateKey);
        currency.rate = rateValue.toDouble(-1.0);

        if (currency.code.isEmpty()) {
            if (error)
                *error = QStringLiteral("У валюты №%1 пустой код (code).").arg(index);
            return false;
        }
        if (!rateValue.isDouble() || !currency.isValid()) {
            if (error) {
                *error = QStringLiteral("У валюты %1 некорректный курс: %2. "
                                        "Ожидалось положительное число.")
                             .arg(currency.code,
                                  rateValue.isDouble()
                                      ? QString::number(currency.rate, 'f', 4)
                                      : QStringLiteral("не число"));
            }
            return false;
        }
        if (codes.contains(currency.code)) {
            if (error)
                *error = QStringLiteral("Дублирующийся код валюты: %1.").arg(currency.code);
            return false;
        }
        codes.insert(currency.code);
        rates.append(currency);
    }

    RateTable parsed = fromRates(rates,
                                 root.value(kSourceKey).toString(),
                                 root.value(kDateKey).toString());
    if (parsed.isEmpty()) {
        if (error)
            *error = QStringLiteral("После проверки не осталось ни одной валюты.");
        return false;
    }
    *table = parsed;
    return true;
}

bool RateTable::fromXmlBytes(const QByteArray &data, RateTable *table,
                             QString *error)
{
    if (!table)
        return false;
    const QByteArray payload = withoutBom(data).trimmed();
    if (payload.isEmpty()) {
        if (error)
            *error = QStringLiteral("Файл пуст: данных для импорта нет.");
        return false;
    }

    QXmlStreamReader reader(payload);
    if (!reader.readNextStartElement()) {
        if (error) {
            *error = QStringLiteral("Повреждённый XML: %1 (строка %2, столбец %3).")
                         .arg(reader.errorString())
                         .arg(reader.lineNumber())
                         .arg(reader.columnNumber());
        }
        return false;
    }

    if (reader.name() != QLatin1String("currencyRates")) {
        if (error) {
            *error = QStringLiteral("Корневой элемент «%1», ожидался currencyRates.")
                         .arg(reader.name().toString());
        }
        return false;
    }

    const QXmlStreamAttributes rootAttributes = reader.attributes();
    const QString format = rootAttributes.value(kFormatKey).toString();
    if (format != formatName()) {
        if (error) {
            *error = QStringLiteral("Неизвестный формат XML: атрибут format = «%1», "
                                    "ожидался «%2».")
                         .arg(format.isEmpty() ? QStringLiteral("(нет)") : format,
                              formatName());
        }
        return false;
    }
    bool versionOk = false;
    const int version = rootAttributes.value(kVersionKey).toInt(&versionOk);
    if (!versionOk || version != formatVersion()) {
        if (error) {
            *error = QStringLiteral("Неподдерживаемая версия XML-формата: «%1» "
                                    "(поддерживается %2).")
                         .arg(rootAttributes.value(kVersionKey).toString())
                         .arg(formatVersion());
        }
        return false;
    }

    const QString source = rootAttributes.value(kSourceKey).toString();
    const QString updatedIso = rootAttributes.value(kDateKey).toString();

    QVector<CurrencyRate> rates;
    QSet<QString> codes;
    while (reader.readNextStartElement()) {
        if (reader.name() != QLatin1String("rate")) {
            reader.skipCurrentElement();
            continue;
        }
        const QXmlStreamAttributes attributes = reader.attributes();
        CurrencyRate currency;
        currency.code = attributes.value(kCodeKey).toString().trimmed().toUpper();
        if (currency.code.isEmpty()) {
            if (error)
                *error = QStringLiteral("Элемент rate без атрибута code "
                                        "(строка %1).").arg(reader.lineNumber());
            return false;
        }
        bool rateOk = false;
        const QStringView valueAttribute = attributes.value(kValueKey);
        if (valueAttribute.isEmpty()) {
            if (error) {
                *error = QStringLiteral("Элемент rate без атрибута value "
                                        "(строка %1).").arg(reader.lineNumber());
            }
            return false;
        }
        currency.rate = valueAttribute.toDouble(&rateOk);
        if (!rateOk || !currency.isValid()) {
            if (error) {
                *error = QStringLiteral("У валюты %1 некорректный атрибут value = «%2» "
                                        "(строка %3).")
                             .arg(currency.code, valueAttribute.toString())
                             .arg(reader.lineNumber());
            }
            return false;
        }
        if (codes.contains(currency.code)) {
            if (error)
                *error = QStringLiteral("Дублирующийся код валюты: %1.").arg(currency.code);
            return false;
        }

        while (reader.readNextStartElement()) {
            if (reader.name() == QLatin1String("name"))
                currency.name = reader.readElementText().trimmed();
            else
                reader.skipCurrentElement();
        }
        if (currency.name.isEmpty())
            currency.name = currency.code;
        codes.insert(currency.code);
        rates.append(currency);
    }

    if (reader.hasError()) {
        if (error) {
            *error = QStringLiteral("Повреждённый XML: %1 (строка %2, столбец %3).")
                         .arg(reader.errorString())
                         .arg(reader.lineNumber())
                         .arg(reader.columnNumber());
        }
        return false;
    }
    if (rates.isEmpty()) {
        if (error)
            *error = QStringLiteral("В файле нет ни одного элемента rate.");
        return false;
    }

    *table = fromRates(rates, source, updatedIso);
    return true;
}

QString RateTable::detectFormat(const QByteArray &data)
{
    const QByteArray payload = withoutBom(data).trimmed();
    if (payload.isEmpty())
        return QString();
    const char first = payload.at(0);
    if (first == '<')
        return QStringLiteral("xml");
    if (first == '{' || first == '[')
        return QStringLiteral("json");
    return QString();
}
