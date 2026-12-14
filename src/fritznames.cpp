#include "fritznames.h"

#include <QNetworkProxy>
#include <QNetworkReply>
#include <QXmlStreamReader>

namespace {
struct HostEntry {
    bool found = false;
    QString name;
    QString errorCode;
};

HostEntry parseEntry(const QByteArray &body)
{
    QXmlStreamReader xml(body);
    HostEntry entry;
    while (!xml.atEnd()) {
        xml.readNext();
        if (!xml.isStartElement()) {
            continue;
        }
        if (xml.name() == u"GetSpecificHostEntryResponse"
            && xml.namespaceUri() == u"urn:dslforum-org:service:Hosts:1") {
            entry.found = true;
            while (xml.readNextStartElement()) {
                if (xml.name() == u"NewHostName") {
                    entry.name = xml.readElementText().trimmed();
                } else {
                    xml.skipCurrentElement();
                }
            }
        } else if (xml.name() == u"errorCode"
                   && xml.namespaceUri() == u"urn:schemas-upnp-org:control-1-0") {
            entry.errorCode = xml.readElementText().trimmed();
        }
    }
    return xml.hasError() ? HostEntry{} : entry;
}
}

FritzNames::FritzNames(QUrl endpoint) : m_endpoint(std::move(endpoint))
{
    m_network.setProxy(QNetworkProxy::NoProxy);
}

void FritzNames::lookup(const QStringList &addresses)
{
    m_pending = addresses;
    m_names.clear();
    requestNextName();
}

void FritzNames::requestNextName()
{
    if (m_pending.isEmpty()) {
        emit finished(m_names, {});
        return;
    }

    const auto mac = m_pending.takeFirst();
    QNetworkRequest request(m_endpoint);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("text/xml; charset=utf-8"));
    request.setRawHeader("SOAPACTION", "\"urn:dslforum-org:service:Hosts:1#GetSpecificHostEntry\"");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(2500);

    const auto body = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
        "<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\""
        " s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\">"
        "<s:Body><u:GetSpecificHostEntry xmlns:u=\"urn:dslforum-org:service:Hosts:1\">"
        "<NewMACAddress>%1</NewMACAddress></u:GetSpecificHostEntry></s:Body></s:Envelope>")
        .arg(mac.toHtmlEscaped()).toUtf8();
    auto *reply = m_network.post(request, body);
    connect(reply, &QNetworkReply::finished, this, [this, reply, mac] {
        const auto entry = parseEntry(reply->readAll());
        const auto httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const bool succeeded = reply->error() == QNetworkReply::NoError && httpStatus == 200 && entry.found;
        reply->deleteLater();
        if (succeeded || entry.errorCode == QStringLiteral("714")) {
            m_names.insert(mac, entry.name);
            requestNextName();
            return;
        }

        m_pending.clear();
        const auto error = httpStatus == 401 || httpStatus == 403 || httpStatus == 404
            || entry.errorCode == QStringLiteral("401") || entry.errorCode == QStringLiteral("606")
            ? tr("Der Gerätedienst der FRITZ!Box ist nicht verfügbar. Prüfe den Zugriff für Anwendungen.")
            : tr("Die FRITZ!Box-Gerätenamen konnten nicht gelesen werden.");
        emit finished(m_names, error);
    });
}
