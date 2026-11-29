#ifndef RATECLIENT_H
#define RATECLIENT_H

#include <QObject>
#include <QString>

#include "ratetable.h"

class QNetworkAccessManager;
class QNetworkReply;

// HTTP-клиент курсов ЦБ РФ.
//
// Выполняет асинхронный GET-запрос к открытому API cbr-xml-daily.ru,
// разбирает ответ через QJsonDocument и отдаёт наружу готовую RateTable.
// При любой ошибке (нет сети, таймаут, неверный JSON) излучает
// fetchFailed(QString) — окно в этом случае переходит на встроенные курсы.
class RateClient : public QObject
{
    Q_OBJECT

public:
    explicit RateClient(QObject *parent = nullptr);

    bool isBusy() const { return m_reply != nullptr; }
    void fetch();

    static QString endpoint();

signals:
    void ratesFetched(const RateTable &table);
    void fetchFailed(const QString &message);

private:
    void onReplyFinished();

    QNetworkAccessManager *m_manager = nullptr;
    QNetworkReply *m_reply = nullptr;
};

#endif // RATECLIENT_H
