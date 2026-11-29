#include "rateprovider.h"

#include <QDateTime>

QString RateProvider::builtInSource()
{
    return QStringLiteral("встроенный справочник (демонстрационные курсы)");
}

RateTable RateProvider::builtInTable()
{
    // Значения за одну единицу валюты в рублях. Это резервный набор:
    // при наличии сети приложение получает официальные курсы ЦБ РФ.
    const QVector<CurrencyRate> rates = {
        {QStringLiteral("RUB"), QStringLiteral("Российский рубль"), 1.0},
        {QStringLiteral("USD"), QStringLiteral("Доллар США"), 78.45},
        {QStringLiteral("EUR"), QStringLiteral("Евро"), 91.80},
        {QStringLiteral("GBP"), QStringLiteral("Фунт стерлингов"), 103.60},
        {QStringLiteral("CNY"), QStringLiteral("Китайский юань"), 10.82},
        {QStringLiteral("JPY"), QStringLiteral("Японская иена"), 0.51},
        {QStringLiteral("KZT"), QStringLiteral("Казахстанский тенге"), 0.16},
        {QStringLiteral("TRY"), QStringLiteral("Турецкая лира"), 2.26},
        {QStringLiteral("UAH"), QStringLiteral("Украинская гривна"), 1.86},
        {QStringLiteral("BYN"), QStringLiteral("Белорусский рубль"), 24.10},
        {QStringLiteral("AMD"), QStringLiteral("Армянский драм"), 0.20},
        {QStringLiteral("GEL"), QStringLiteral("Грузинский лари"), 28.70},
    };
    return RateTable::fromRates(rates, builtInSource(),
                                QDateTime::currentDateTime().toString(Qt::ISODate));
}
