#pragma once

#include "fritznames.h"

#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QTimer>
#include <QVariantList>

class Discovery : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList interfaces READ interfaces NOTIFY interfacesChanged)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY resultChanged)
    Q_PROPERTY(QString error READ error NOTIFY resultChanged)
    Q_PROPERTY(QString note READ note NOTIFY resultChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    Q_PROPERTY(bool needsLanPermission READ needsLanPermission NOTIFY resultChanged)
    Q_PROPERTY(bool requestingLanPermission READ requestingLanPermission NOTIFY requestingLanPermissionChanged)
    Q_PROPERTY(bool readingFritzNames READ readingFritzNames NOTIFY fritzChanged)
    Q_PROPERTY(QString fritzStatus READ fritzStatus NOTIFY fritzChanged)

public:
    explicit Discovery(QUrl fritzEndpoint = QUrl(QStringLiteral("http://fritz.box:49000/upnp/control/hosts")));

    QStringList interfaces() const { return m_interfaces; }
    QVariantList devices() const { return m_devices; }
    QString error() const { return m_error; }
    QString note() const { return m_note; }
    bool scanning() const { return m_scanning; }
    bool needsLanPermission() const { return m_needsLanPermission; }
    bool requestingLanPermission() const { return m_requestingLanPermission; }
    bool readingFritzNames() const { return m_readingFritzNames; }
    QString fritzStatus() const { return m_fritzStatus; }

    Q_INVOKABLE void scan(const QString &interfaceName);
    Q_INVOKABLE void requestLanPermission();
    Q_INVOKABLE bool saveLocalName(const QString &mac, const QString &name);
    Q_INVOKABLE void readFritzNames();

signals:
    void interfacesChanged();
    void resultChanged();
    void scanningChanged();
    void requestingLanPermissionChanged();
    void fritzChanged();

private:
    void refreshInterfaces();
    void finish(QString error, QVariantList devices = {}, QString note = {}, bool needsLanPermission = false);
    void finishLanPermissionRequest(const QString &error = {});

    QProcess m_process;
    QProcess m_permissionProcess;
    QTimer m_timeout;
    FritzNames m_fritz;
    QHash<QString, QString> m_fritzNames;
    QStringList m_interfaces;
    QVariantList m_devices;
    QString m_error;
    QString m_note;
    QString m_fritzStatus;
    QString m_scanInterface;
    bool m_scanning = false;
    bool m_needsLanPermission = false;
    bool m_requestingLanPermission = false;
    bool m_scanAfterPermission = false;
    bool m_readingFritzNames = false;
};
