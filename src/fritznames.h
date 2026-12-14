#pragma once

#include <QHash>
#include <QNetworkAccessManager>
#include <QStringList>
#include <QUrl>

class FritzNames : public QObject
{
    Q_OBJECT

public:
    explicit FritzNames(QUrl endpoint);
    void lookup(const QStringList &addresses);

signals:
    void finished(const QHash<QString, QString> &names, const QString &error);

private:
    void requestNextName();

    QNetworkAccessManager m_network;
    const QUrl m_endpoint;
    QStringList m_pending;
    QHash<QString, QString> m_names;
};
