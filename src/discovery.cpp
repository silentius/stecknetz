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
            finish(tr("The discovery service could not start."));
        }
    });
    connect(&m_process, &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus status) {
        const auto result = QJsonDocument::fromJson(m_process.readAllStandardOutput()).object();
        if (status == QProcess::CrashExit) {
            finish(tr("The scan was interrupted. Try again."));
            return;
        }
        if (exitCode != 0 || !result.value(QStringLiteral("devices")).isArray()) {
            const bool needsLanPermission = result.value(QStringLiteral("code")).toString()
                == QStringLiteral("lan_permission_required");
            if (needsLanPermission && m_scanAfterPermission) {
                finish(tr("The discovery service cannot use the granted LAN access in this session."));
                return;
            }
            const auto error = result.value(QStringLiteral("error")).toString();
            finish(error.isEmpty() ? tr("The discovery service returned an unreadable response.") : error,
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
            finishLanPermissionRequest(tr("The system authorization prompt could not start."));
        }
    });
    connect(&m_permissionProcess, &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus status) {
        if (status == QProcess::NormalExit && exitCode == 0) {
            finishLanPermissionRequest();
        } else if (status == QProcess::NormalExit && exitCode == 126) {
            finishLanPermissionRequest(tr("The LAN access request was canceled."));
        } else if (status == QProcess::NormalExit && exitCode == 127) {
            finishLanPermissionRequest(tr("System authorization failed. Check whether a graphical PolicyKit agent is available."));
        } else {
            finishLanPermissionRequest(tr("LAN access could not be saved for the discovery service."));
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
            m_fritzStatus = tr("The FRITZ!Box reported no names for these MAC addresses.");
        } else {
            m_fritzStatus = matched == 1 ? tr("Loaded 1 name from the FRITZ!Box.")
                                        : tr("Loaded %1 names from the FRITZ!Box.").arg(matched);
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
        finish(tr("The selected LAN interface is no longer connected."));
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
        finish(tr("Granting access from the app requires pkexec and setcap. See the README for manual setup."));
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
