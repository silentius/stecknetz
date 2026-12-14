#include "discovery.h"
#include "interfaces.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>

namespace {
QString discoveryExecutable()
{
    return QCoreApplication::applicationDirPath() + QStringLiteral("/stecknetz-discovery");
}

QSettings localNames()
{
    const auto configDir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    return QSettings(configDir + QStringLiteral("/geraetenamen.ini"), QSettings::IniFormat);
}
}

Discovery::Discovery(QUrl fritzEndpoint) : m_fritz(std::move(fritzEndpoint))
{
    refreshInterfaces();
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(6000);
    connect(&m_timeout, &QTimer::timeout, &m_process, &QProcess::kill);
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            finish(tr("Der Suchdienst konnte nicht gestartet werden."));
        }
    });
    connect(&m_process, &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus status) {
        const auto result = QJsonDocument::fromJson(m_process.readAllStandardOutput()).object();
        if (status == QProcess::CrashExit) {
            finish(tr("Die Suche wurde unterbrochen. Starte sie erneut."));
            return;
        }
        if (exitCode != 0 || !result.value(QStringLiteral("devices")).isArray()) {
            const bool needsLanPermission = result.value(QStringLiteral("code")).toString()
                == QStringLiteral("lan_permission_required");
            if (needsLanPermission && m_scanAfterPermission) {
                finish(tr("Der Suchdienst kann die erteilte LAN-Freigabe in dieser Sitzung nicht nutzen."));
                return;
            }
            const auto error = result.value(QStringLiteral("error")).toString();
            finish(error.isEmpty() ? tr("Der Suchdienst hat keine lesbare Antwort geliefert.") : error,
                   {}, {}, needsLanPermission);
            return;
        }
        finish({}, result.value(QStringLiteral("devices")).toVariant().toList(),
               result.value(QStringLiteral("note")).toString());
    });
    m_permissionProcess.setStandardOutputFile(QProcess::nullDevice());
    m_permissionProcess.setStandardErrorFile(QProcess::nullDevice());
    connect(&m_permissionProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            finishLanPermissionRequest(tr("Die Systemabfrage konnte nicht gestartet werden."));
        }
    });
    connect(&m_permissionProcess, &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus status) {
        if (status == QProcess::NormalExit && exitCode == 0) {
            finishLanPermissionRequest();
        } else if (status == QProcess::NormalExit && exitCode == 126) {
            finishLanPermissionRequest(tr("Die LAN-Freigabe wurde abgebrochen."));
        } else if (status == QProcess::NormalExit && exitCode == 127) {
            finishLanPermissionRequest(tr("Die Systemfreigabe war nicht möglich. Prüfe, ob eine PolicyKit-Anmeldung verfügbar ist."));
        } else {
            finishLanPermissionRequest(tr("Die LAN-Freigabe konnte für den Suchdienst nicht gespeichert werden."));
        }
    });
    connect(&m_fritz, &FritzNames::finished, this, [this](const auto &names, const QString &error) {
        for (auto name = names.cbegin(); name != names.cend(); ++name) {
            m_fritzNames.insert(name.key(), name.value());
        }
        for (auto &entry : m_devices) {
            auto device = entry.toMap();
            device.insert(QStringLiteral("fritzName"), m_fritzNames.value(device.value(QStringLiteral("mac")).toString()));
            entry = device;
        }
        const int matched = std::count_if(names.cbegin(), names.cend(), [](const auto &name) { return !name.isEmpty(); });
        if (!error.isEmpty()) {
            m_fritzStatus = error;
        } else if (matched == 0) {
            m_fritzStatus = tr("Die FRITZ!Box meldet keine Namen zu diesen MAC-Adressen.");
        } else {
            m_fritzStatus = matched == 1 ? tr("Einen Namen aus der FRITZ!Box übernommen.")
                                        : tr("%1 Namen aus der FRITZ!Box übernommen.").arg(matched);
        }
        m_readingFritzNames = false;
        emit resultChanged();
        emit fritzChanged();
    });
}

void Discovery::scan(const QString &interfaceName)
{
    if (m_scanning || m_readingFritzNames || m_requestingLanPermission) {
        return;
    }
    m_fritzStatus.clear();
    emit fritzChanged();
    refreshInterfaces();
    if (!interfaceName.isEmpty() && !m_interfaces.contains(interfaceName)) {
        finish(tr("Die gewählte LAN-Schnittstelle ist nicht mehr verbunden."));
        return;
    }
    m_scanInterface = interfaceName;
    m_scanning = true;
    emit scanningChanged();
    m_timeout.start();
    m_process.start(discoveryExecutable(),
                    interfaceName.isEmpty() ? QStringList{} : QStringList{interfaceName});
}

void Discovery::requestLanPermission()
{
    if (!m_needsLanPermission || m_requestingLanPermission || m_scanning || m_readingFritzNames) {
        return;
    }
    // Resolve privileged commands only in system directories, independently of the user's PATH.
    const auto pkexec = QStandardPaths::findExecutable(QStringLiteral("pkexec"),
        {QStringLiteral("/usr/bin"), QStringLiteral("/bin")});
    const auto setcap = QStandardPaths::findExecutable(QStringLiteral("setcap"),
        {QStringLiteral("/usr/sbin"), QStringLiteral("/usr/bin"), QStringLiteral("/sbin"), QStringLiteral("/bin")});
    if (pkexec.isEmpty() || setcap.isEmpty()) {
        finish(tr("Für die Freigabe im Fenster fehlen pkexec oder setcap. Die manuelle Einrichtung steht in der README."));
        return;
    }

    m_requestingLanPermission = true;
    emit requestingLanPermissionChanged();
    m_permissionProcess.start(pkexec, {QStringLiteral("--disable-internal-agent"), setcap,
                                    QStringLiteral("cap_net_raw=ep"), discoveryExecutable()}, QIODevice::ReadOnly);
}

void Discovery::finishLanPermissionRequest(const QString &error)
{
    m_requestingLanPermission = false;
    if (error.isEmpty()) {
        m_scanAfterPermission = true;
        scan(m_scanInterface);
    } else {
        finish(error, {}, {}, true);
    }
    emit requestingLanPermissionChanged();
}

void Discovery::readFritzNames()
{
    if (m_scanning || m_readingFritzNames || m_requestingLanPermission || m_devices.isEmpty()) {
        return;
    }
    m_readingFritzNames = true;
    m_fritzStatus.clear();
    emit fritzChanged();
    QStringList addresses;
    for (const auto &entry : m_devices) {
        addresses.append(entry.toMap().value(QStringLiteral("mac")).toString());
    }
    m_fritz.lookup(addresses);
}

bool Discovery::saveLocalName(const QString &mac, const QString &name)
{
    const auto device = std::find_if(m_devices.begin(), m_devices.end(), [&mac](const QVariant &entry) {
        return entry.toMap().value(QStringLiteral("mac")).toString() == mac;
    });
    const auto trimmed = name.trimmed();
    if (device == m_devices.end() || mac.isEmpty() || trimmed.size() > 64) {
        return false;
    }

    auto settings = localNames();
    if (trimmed.isEmpty()) {
        settings.remove(mac);
    } else {
        settings.setValue(mac, trimmed);
    }
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        return false;
    }

    auto updated = device->toMap();
    updated.insert(QStringLiteral("localName"), trimmed);
    *device = updated;
    emit resultChanged();
    return true;
}

void Discovery::refreshInterfaces()
{
    QStringList names;
    for (const auto &interface : ethernetInterfaces()) {
        names.append(interface.name());
    }
    if (m_interfaces != names) {
        m_interfaces = names;
        emit interfacesChanged();
    }
}

void Discovery::finish(QString error, QVariantList devices, QString note, bool needsLanPermission)
{
    m_timeout.stop();
    const auto settings = localNames();
    for (auto &entry : devices) {
        auto device = entry.toMap();
        const auto mac = device.value(QStringLiteral("mac")).toString();
        device.insert(QStringLiteral("localName"), settings.value(mac));
        device.insert(QStringLiteral("fritzName"), m_fritzNames.value(mac));
        entry = device;
    }
    m_devices = std::move(devices);
    m_error = std::move(error);
    m_note = std::move(note);
    m_needsLanPermission = needsLanPermission;
    m_scanAfterPermission = false;
    emit resultChanged();
    if (m_scanning) {
        m_scanning = false;
        emit scanningChanged();
    }
}
