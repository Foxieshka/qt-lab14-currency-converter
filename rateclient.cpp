#include "rateclient.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

namespace {

const QString kApiUrl = QStringLiteral("https://www.cbr-xml-daily.ru/daily_json.js");

QByteArray stripBom(const QByteArray &data)
{
    if (data.size() >= 3
        && static_cast<unsigned char>(data.at(0)) == 0xEF
        && static_cast<unsigned char>(data.at(1)) == 0xBB
        && static_cast<unsigned char>(data.at(2)) == 0xBF) {
        return data.mid(3);
    }
    return data;
}

} // namespace

RateClient::RateClient(QObject *parent)
    : QObject(parent)
    , m_manager(new QNetworkAccessManager(this))
{
}

QString RateClient::endpoint()
{
    return kApiUrl;
}

void RateClient::fetch()
{
    if (m_reply)
        return;

    QNetworkRequest request{QUrl(kApiUrl)};
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("CurrencyConverter/1.0 (Qt lab14)"));
    request.setTransferTimeout(6000);

    m_reply = m_manager->get(request);
    connect(m_reply, &QNetworkReply::finished, this, &RateClient::onReplyFinished);
}

void RateClient::onReplyFinished()
{
    QNetworkReply *reply = m_reply;
    m_reply = nullptr;
    if (!reply)
        return;

    const QByteArray body = reply->readAll();
    const QString networkError =
        reply->error() == QNetworkReply::NoError ? QString() : reply->errorString();
    reply->deleteLater();

    if (!networkError.isEmpty()) {
        emit fetchFailed(QStringLiteral("ошибка сети: %1").arg(networkError));
        return;
    }

    const QByteArray payload = stripBom(body).trimmed();
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        emit fetchFailed(QStringLiteral("ответ API не является корректным JSON: %1 "
                                        "(смещение %2)")
                             .arg(parseError.errorString())
                             .arg(parseError.offset));
        return;
    }
    if (!document.isObject()) {
        emit fetchFailed(QStringLiteral("ответ API: ожидался JSON-объект"));
        return;
    }

    const QJsonObject root = document.object();
    const QJsonObject valute = root.value(QStringLiteral("Valute")).toObject();
    if (valute.isEmpty()) {
        emit fetchFailed(QStringLiteral("в ответе API отсутствует блок Valute"));
        return;
    }

    QVector<CurrencyRate> rates;
    for (auto it = valute.constBegin(); it != valute.constEnd(); ++it) {
        const QJsonObject item = it.value().toObject();
        CurrencyRate currency;
        currency.code = item.value(QStringLiteral("CharCode")).toString().trimmed().toUpper();
        currency.name = item.value(QStringLiteral("Name")).toString().trimmed();
        const int nominal = item.value(QStringLiteral("Nominal")).toInt(1);
        const double value = item.value(QStringLiteral("Value")).toDouble();
        if (currency.code.isEmpty() || nominal <= 0 || value <= 0.0)
            continue;
        // ЦБ РФ задаёт стоимость Nominal единиц валюты — приводим к одной.
        currency.rate = value / nominal;
        rates.append(currency);
    }
    if (rates.size() < 3) {
        emit fetchFailed(QStringLiteral("в ответе API слишком мало валют: %1")
                             .arg(rates.size()));
        return;
    }

    RateTable table = RateTable::fromRates(
        rates, QStringLiteral("ЦБ РФ (cbr-xml-daily.ru)"),
        root.value(QStringLiteral("Date")).toString());
    emit ratesFetched(table);
}
