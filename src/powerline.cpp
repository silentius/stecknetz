#include "interfaces.h"

#include <QByteArrayView>
#include <QDeadlineTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QtEndian>

#include <arpa/inet.h>
#include <linux/if_ether.h>
#include <linux/if_packet.h>
#include <poll.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <optional>
#include <tuple>

namespace {
constexpr quint16 homePlugEtherType = 0x88E1;
constexpr quint16 mediaxtreamEtherType = 0x8912;
constexpr quint16 discoverRequest = 0xA070;
constexpr quint16 stationInfoRequest = 0xA04C;
constexpr quint16 broadcomNetworkRequest = 0xA028;
constexpr quint16 versionRequest = 0xA000; // VS_SW_VER.REQ
constexpr quint16 networkRequest = 0xA038; // VS_NW_INFO.REQ
constexpr quint16 hfidRequest = 0x6040; // CM_HFID.REQ
constexpr char readUserHfid = 0x01;
constexpr int hfidSize = 64;
constexpr int networkIdSize = 7;
constexpr int replyWindowMs = 700;
const auto localManagement = QByteArray::fromHex("00b052000001");
const auto qualcommOui = localManagement.first(3);
const auto gigleOui = QByteArray::fromHex("001f84");
const auto broadcast = QByteArray(ETH_ALEN, char(0xff));
constexpr quint8 discoverSequence = 1;
constexpr quint8 stationInfoSequence = 2;
constexpr quint8 networkInfoSequence = 3;
const auto discoverPayload = QByteArray(1, char(discoverSequence))
    + QByteArray::fromHex("a397a25553bef1fcf9796b521413e9e2");
const auto stationInfoPayload = QByteArray(1, char(stationInfoSequence));
const auto broadcomNetworkPayload = QByteArray(1, char(networkInfoSequence)) + QByteArray(2, '\0');
const auto hfidPayload = QByteArray(1, readUserHfid);
const auto homePlugFactoryId = QByteArray::fromHex("b0f2e695666b03");

struct Interface {
    QString name;
    QByteArray mac;
};

struct Adapter {
    QString alias;
    QString firmware;
    QSet<int> lan;
    QSet<int> powerline;
    QSet<int> qualcommLan;
    QSet<int> membershipReplies;
    QSet<int> broadcom;
    QSet<QByteArray> networkIds;
};

struct NetworkMembership {
    QByteArray networkId;
    QSet<QByteArray> members;
};

struct Reply {
    int interfaceIndex;
    QByteArray source;
    quint16 protocol;
    quint16 type;
    quint8 version;
    quint8 sequence;
    int lastFragment;
    int fragment;
    QByteArrayView payload;
};

struct PacketSocket {
    explicit PacketSocket(quint16 protocol)
        : fd(socket(AF_PACKET, SOCK_RAW | SOCK_CLOEXEC | SOCK_NONBLOCK, htons(protocol))),
          error(fd < 0 ? errno : 0)
    {
    }

    const int fd;
    const int error;
    ~PacketSocket()
    {
        if (fd >= 0) {
            close(fd);
        }
    }
};

bool isDeviceAddress(QByteArrayView mac)
{
    return mac.size() == ETH_ALEN && !(quint8(mac[0]) & 1)
        && mac != QByteArrayView("\0\0\0\0\0\0", ETH_ALEN) && mac != localManagement;
}

struct Request {
    quint16 protocol;
    quint16 type;
    quint8 version;
    QByteArrayView payload = {};
};

bool sendRequest(int fd, int index, QByteArrayView source, QByteArrayView destination, Request request)
{
    int payloadOffset = request.version == 0 ? 17 : 19;
    QByteArray frame(ETH_ZLEN, '\0');
    std::memcpy(frame.data(), destination.data(), ETH_ALEN);
    std::memcpy(frame.data() + ETH_ALEN, source.data(), ETH_ALEN);
    qToBigEndian(request.protocol, frame.data() + 12);
    frame[14] = char(request.version);
    qToLittleEndian(request.type, frame.data() + 15);
    if (request.type != hfidRequest) {
        const auto &oui = request.protocol == homePlugEtherType ? qualcommOui : gigleOui;
        std::memcpy(frame.data() + payloadOffset, oui.data(), oui.size());
        payloadOffset += oui.size();
    }
    if (!request.payload.isEmpty()) {
        std::memcpy(frame.data() + payloadOffset, request.payload.data(), request.payload.size());
    }

    sockaddr_ll address{};
    address.sll_family = AF_PACKET;
    address.sll_ifindex = index;
    address.sll_protocol = htons(request.protocol);
    address.sll_halen = ETH_ALEN;
    std::memcpy(address.sll_addr, destination.data(), ETH_ALEN);
    return sendto(fd, frame.constData(), frame.size(), 0,
                  reinterpret_cast<const sockaddr *>(&address), sizeof(address)) == frame.size();
}

std::optional<Reply> readReply(QByteArrayView frame, QByteArrayView host, int index)
{
    if (frame.size() < 20 || frame.first(ETH_ALEN) != host) {
        return std::nullopt;
    }
    const auto source = frame.sliced(ETH_ALEN, ETH_ALEN);
    const auto version = quint8(frame[14]);
    const auto protocol = qFromBigEndian<quint16>(frame.data() + 12);
    const bool qualcomm = protocol == homePlugEtherType;
    const bool broadcom = protocol == mediaxtreamEtherType;
    if ((!qualcomm && !broadcom) || (qualcomm && version > 1) || (broadcom && version != 2)
        || !isDeviceAddress(source) || source == host) {
        return std::nullopt;
    }
    const auto type = qFromLittleEndian<quint16>(frame.data() + 15);
    const int fmi = version == 0 ? 0 : quint8(frame[17]);
    const int sequence = version == 0 ? 0 : quint8(frame[18]);
    const int lastFragment = fmi >> 4;
    const int fragment = fmi & 15;
    if (fragment > lastFragment || (lastFragment && (!qualcomm || type != networkRequest + 1))) {
        return std::nullopt;
    }
    int payloadOffset = version == 0 ? 17 : 19;
    const auto &oui = qualcomm ? qualcommOui : gigleOui;
    if (fragment == 0 && !(qualcomm && type == hfidRequest + 1)) {
        if (frame.size() < payloadOffset + 3 || frame.sliced(payloadOffset, 3) != oui) {
            return std::nullopt;
        }
        payloadOffset += 3;
    }
    return Reply{index, source.toByteArray(), protocol, type, version, quint8(sequence), lastFragment,
                 fragment, frame.sliced(payloadOffset)};
}

class NetworkFragments
{
public:
    std::optional<QByteArray> add(const Reply &reply)
    {
        const auto key = std::make_tuple(reply.interfaceIndex, reply.source, reply.sequence);
        auto entry = m_pending.find(key);
        if (entry == m_pending.end()) {
            if (m_pending.size() >= 128) {
                return std::nullopt;
            }
            entry = m_pending.insert(key, QList<QByteArray>(reply.lastFragment + 1));
        }
        if (entry->size() != reply.lastFragment + 1 || reply.payload.isEmpty()) {
            return std::nullopt;
        }
        (*entry)[reply.fragment] = reply.payload.toByteArray();
        if (std::any_of(entry->cbegin(), entry->cend(), [](const auto &part) { return part.isEmpty(); })) {
            return std::nullopt;
        }
        QByteArray payload;
        for (const auto &part : *entry) {
            payload += part;
        }
        m_pending.erase(entry);
        return payload;
    }

private:
    QMap<std::tuple<int, QByteArray, quint8>, QList<QByteArray>> m_pending;
};

std::optional<QString> readFirmware(QByteArrayView payload)
{
    if (payload.size() < 3 || payload[0] != 0) {
        return std::nullopt;
    }
    const int length = quint8(payload[2]);
    if (length > payload.size() - 3) {
        return std::nullopt;
    }
    auto version = payload.sliced(3, length);
    const auto terminator = version.indexOf('\0');
    if (terminator >= 0) {
        version = version.first(terminator);
    }
    // Firmware names are ASCII. Avoid forwarding control characters to the UI.
    if (!std::all_of(version.begin(), version.end(), [](uchar byte) {
            return byte >= ' ' && byte <= '~';
        })) {
        return QString{};
    }
    return QString::fromLatin1(version.data(), version.size()).trimmed();
}

QByteArray readNetworkId(QByteArrayView id)
{
    if (id.size() != networkIdSize || id == QByteArrayView("\xff\xff\xff\xff\xff\xff\xff", networkIdSize)
        || (id.first(6) == QByteArrayView("\0\0\0\0\0\0", 6) && (quint8(id[6]) & 0x0f) == 0)) {
        return {};
    }
    return id.toByteArray();
}

bool isFactoryNetwork(QByteArrayView id)
{
    // The full NID groups devices. The factory check compares just the 52-bit network offset.
    return id.size() == networkIdSize && id.first(6) == QByteArrayView(homePlugFactoryId).first(6)
        && (quint8(id[6]) & 0x0f) == quint8(homePlugFactoryId.at(6));
}

std::optional<QList<NetworkMembership>> readMemberships(QByteArrayView payload, quint8 version)
{
    // VS_NW_INFO has different network and station records in MME versions 0 and 1.
    const bool extended = version == 1;
    const int countOffset = extended ? 5 : 0;
    const int networkSize = extended ? 32 : 18;
    const int localTeiOffset = extended ? 10 : 8;
    const int coordinatorOffset = extended ? 16 : 10;
    const int stationCountOffset = extended ? 26 : 17;
    const int stationSize = extended ? 24 : 15;
    if (payload.size() <= countOffset) {
        return std::nullopt;
    }
    const int networkCount = quint8(payload[countOffset]);
    payload = payload.sliced(countOffset + 1);
    QList<NetworkMembership> networks;
    for (int network = 0; network < networkCount; ++network) {
        if (payload.size() < networkSize) {
            return std::nullopt;
        }
        NetworkMembership membership;
        const auto localTei = quint8(payload[localTeiOffset]);
        if (localTei != 0 && localTei != 0xff) {
            membership.networkId = readNetworkId(payload.first(networkIdSize));
        }
        const auto coordinator = payload.sliced(coordinatorOffset, ETH_ALEN);
        if (isDeviceAddress(coordinator)) {
            membership.members.insert(coordinator.toByteArray());
        }
        const int stationCount = quint8(payload[stationCountOffset]);
        payload = payload.sliced(networkSize);
        const int stationsSize = stationCount * stationSize;
        if (payload.size() < stationsSize) {
            return std::nullopt;
        }
        for (int station = 0; station < stationCount; ++station) {
            const auto mac = payload.sliced(station * stationSize, ETH_ALEN);
            if (isDeviceAddress(mac)) {
                membership.members.insert(mac.toByteArray());
            }
        }
        payload = payload.sliced(stationsSize);
        networks.append(std::move(membership));
    }
    return networks;
}

QSet<QByteArray> readBroadcomNetworkIds(QByteArrayView payload)
{
    constexpr int recordSize = 19;
    constexpr int membershipStatusOffset = 18;
    if (payload.size() < 2 || quint8(payload[0]) != networkInfoSequence) {
        return {};
    }
    const int networkCount = quint8(payload[1]);
    payload = payload.sliced(2);
    if (payload.size() < networkCount * recordSize) {
        return {};
    }
    QSet<QByteArray> ids;
    for (int index = 0; index < networkCount; ++index) {
        const auto record = payload.sliced(index * recordSize, recordSize);
        if (record[membershipStatusOffset] == 0) {
            const auto id = readNetworkId(record.first(networkIdSize));
            if (!id.isEmpty()) {
                ids.insert(id);
            }
        }
    }
    return ids;
}

QString networkIdStatus(const QSet<QByteArray> &ids)
{
    if (ids.isEmpty()) {
        return {};
    }
    const auto factoryCount = std::count_if(ids.cbegin(), ids.cend(), isFactoryNetwork);
    if (factoryCount > 0) {
        return factoryCount == ids.size() ? QStringLiteral("factory") : QStringLiteral("mixed");
    }
    return QStringLiteral("other");
}

QString decodeAlias(QByteArrayView bytes)
{
    const auto terminator = bytes.indexOf('\0');
    if (terminator >= 0) {
        bytes = bytes.first(terminator);
    }
    auto alias = QString::fromUtf8(bytes);
    alias.removeIf([](QChar character) { return !character.isPrint(); });
    return alias.trimmed();
}

QString readUserAlias(QByteArrayView payload)
{
    if (payload.size() < 1 + hfidSize || payload[0] != readUserHfid) {
        return {};
    }
    return decodeAlias(payload.sliced(1, hfidSize));
}

void addBroadcomAdapter(QMap<QByteArray, Adapter> &adapters, const Reply &reply)
{
    const auto payload = reply.payload;
    if (payload.size() < 3 || quint8(payload[0]) != discoverSequence) {
        return;
    }
    const auto port = quint8(payload[1]);
    const int nameLength = quint8(payload[2]);
    if (port > 4 || nameLength > hfidSize || payload.size() < 3 + nameLength) {
        return;
    }
    auto &adapter = adapters[reply.source];
    adapter.broadcom.insert(reply.interfaceIndex);
    (port < 2 ? adapter.lan : adapter.powerline).insert(reply.interfaceIndex);
    const auto alias = decodeAlias(payload.sliced(3, nameLength));
    if (!alias.isEmpty()) {
        adapter.alias = alias;
    }
}

QString readBroadcomFirmware(QByteArrayView payload)
{
    constexpr int ucodeCountOffset = 25;
    if (payload.size() <= ucodeCountOffset || quint8(payload[0]) != stationInfoSequence) {
        return {};
    }
    const int bootMessageLength = ucodeCountOffset + 1 + 5 * quint8(payload[ucodeCountOffset]) + 4;
    if (payload.size() <= bootMessageLength) {
        return {};
    }
    const int version = bootMessageLength + 1 + quint8(payload[bootMessageLength]);
    if (payload.size() < version + 4) {
        return {};
    }
    return QStringLiteral("%1.%2.%3").arg(quint8(payload[version + 2]))
        .arg(quint8(payload[version + 1])).arg(quint8(payload[version]));
}

template<typename HandleReply>
bool receiveReplies(std::array<pollfd, 2> inputs, const QMap<int, Interface> &interfaces, HandleReply handle)
{
    QDeadlineTimer deadline(replyWindowMs);
    NetworkFragments fragments;
    while (!deadline.hasExpired()) {
        const auto ready = poll(inputs.data(), inputs.size(), int(deadline.remainingTime()));
        if (ready == 0) {
            break;
        }
        if (ready < 0 && errno == EINTR) {
            continue;
        }
        if (ready < 0) {
            return false;
        }
        for (const auto &input : inputs) {
            if (input.revents == 0) {
                continue;
            }
            if (!(input.revents & POLLIN)) {
                return false;
            }
            char buffer[ETH_FRAME_LEN];
            sockaddr_ll sender{};
            socklen_t addressSize = sizeof(sender);
            const auto size = recvfrom(input.fd, buffer, sizeof(buffer), MSG_TRUNC,
                                       reinterpret_cast<sockaddr *>(&sender), &addressSize);
            if (size < 0 && errno != EAGAIN && errno != EINTR) {
                return false;
            }
            if (size <= 0 || size > qsizetype(sizeof(buffer)) || sender.sll_pkttype == PACKET_OUTGOING) {
                continue;
            }
            const auto interface = interfaces.constFind(sender.sll_ifindex);
            if (interface != interfaces.cend()) {
                auto reply = readReply(QByteArrayView(buffer, size), interface->mac, interface.key());
                if (!reply) {
                    continue;
                }
                if (reply->lastFragment == 0) {
                    handle(*reply);
                } else if (const auto payload = fragments.add(*reply)) {
                    reply->payload = *payload;
                    handle(*reply);
                }
            }
        }
    }
    return true;
}

QJsonArray deviceList(const QMap<QByteArray, Adapter> &adapters,
                      const QMap<int, Interface> &interfaces)
{
    // Keep network IDs within the helper and expose only a number for this search.
    QMap<QByteArray, int> networkNumbers;
    for (const auto &adapter : adapters) {
        for (const auto &id : adapter.networkIds) {
            networkNumbers.insert(id, 0);
        }
    }
    int number = 1;
    for (auto &value : networkNumbers) {
        value = number++;
    }

    QJsonArray devices;
    for (bool direct : {true, false}) {
        for (auto device = adapters.cbegin(); device != adapters.cend(); ++device) {
            if ((!device->lan.isEmpty()) != direct) {
                continue;
            }
            QStringList names;
            for (const int index : device->lan | device->powerline) {
                names.append(interfaces.value(index).name);
            }
            names.sort();
            const auto tpLinkMarker = QStringLiteral("tpver_");
            const bool aliasIsFirmware = device->alias.startsWith(tpLinkMarker, Qt::CaseInsensitive);
            const auto firmware = aliasIsFirmware && device->firmware.isEmpty() ? device->alias : device->firmware;
            const auto alias = aliasIsFirmware || device->alias == firmware ? QString{} : device->alias;
            const auto name = aliasIsFirmware || firmware.startsWith(tpLinkMarker, Qt::CaseInsensitive)
                ? QStringLiteral("TP-Link Powerline") : QStringLiteral("HomePlug-Adapter");
            auto ids = device->networkIds.values();
            std::sort(ids.begin(), ids.end());
            QJsonArray networks;
            for (const auto &id : ids) {
                networks.append(QJsonObject{{QStringLiteral("number"), networkNumbers.value(id)},
                                            {QStringLiteral("factory"), isFactoryNetwork(id)}});
            }
            devices.append(QJsonObject{
                {QStringLiteral("name"), name},
                {QStringLiteral("alias"), alias},
                {QStringLiteral("mac"), QString::fromLatin1(device.key().toHex(':').toUpper())},
                {QStringLiteral("firmware"), firmware},
                {QStringLiteral("networkIdStatus"), networkIdStatus(device->networkIds)},
                {QStringLiteral("networks"), networks},
                {QStringLiteral("direct"), direct},
                {QStringLiteral("interfaces"), names.join(QStringLiteral(", "))}
            });
        }
    }
    return devices;
}

int printResult(const QJsonObject &result, int exitCode = 0)
{
    const auto json = QJsonDocument(result).toJson(QJsonDocument::Compact);
    std::fwrite(json.constData(), 1, size_t(json.size()), stdout);
    return exitCode;
}

int fail(const QString &message, const QString &code = {})
{
    QJsonObject result{{QStringLiteral("error"), message}};
    if (!code.isEmpty()) {
        result.insert(QStringLiteral("code"), code);
    }
    return printResult(result, 1);
}

int scanPowerline(QMap<int, Interface> interfaces)
{
    const PacketSocket qualcomm(homePlugEtherType);
    const PacketSocket broadcom(mediaxtreamEtherType);
    if (qualcomm.fd < 0 || broadcom.fd < 0) {
        if (qualcomm.error == EPERM || qualcomm.error == EACCES
            || broadcom.error == EPERM || broadcom.error == EACCES) {
            return fail(QStringLiteral("Der Suchdienst braucht eine einmalige LAN-Freigabe (CAP_NET_RAW)."),
                        QStringLiteral("lan_permission_required"));
        }
        return fail(QStringLiteral("Der Suchdienst konnte keinen Ethernet-Socket öffnen."));
    }

    QStringList partialInterfaces;
    for (auto interface = interfaces.begin(); interface != interfaces.end();) {
        const bool sentQualcomm = sendRequest(qualcomm.fd, interface.key(), interface->mac,
                                              localManagement, {homePlugEtherType, versionRequest, 0});
        const bool sentBroadcom = sendRequest(broadcom.fd, interface.key(), interface->mac,
                                              broadcast, {mediaxtreamEtherType, discoverRequest, 1, discoverPayload});
        if (!sentQualcomm || !sentBroadcom) {
            partialInterfaces.append(interface->name);
        }
        if (sentQualcomm || sentBroadcom) {
            ++interface;
        } else {
            interface = interfaces.erase(interface);
        }
    }
    if (interfaces.isEmpty()) {
        return fail(QStringLiteral("Die Suchanfrage konnte auf keiner LAN-Schnittstelle gesendet werden."));
    }
    const auto readError = QStringLiteral("Die Ethernet-Antworten konnten nicht gelesen werden.");
    const std::array<pollfd, 2> inputs{{{qualcomm.fd, POLLIN, 0}, {broadcom.fd, POLLIN, 0}}};

    QMap<QByteArray, Adapter> adapters;
    if (!receiveReplies(inputs, interfaces, [&](const Reply &reply) {
            if (reply.protocol == mediaxtreamEtherType && reply.type == discoverRequest + 1) {
                addBroadcomAdapter(adapters, reply);
            } else if (reply.protocol == homePlugEtherType && reply.type == versionRequest + 1
                       && reply.version == 0) {
                if (const auto firmware = readFirmware(reply.payload)) {
                    auto &adapter = adapters[reply.source];
                    if (!firmware->isEmpty()) {
                        adapter.firmware = *firmware;
                    }
                    adapter.lan.insert(reply.interfaceIndex);
                    adapter.qualcommLan.insert(reply.interfaceIndex);
                }
            }
        })) {
        return fail(readError);
    }

    bool awaitingDetails = false;
    for (auto adapter = adapters.cbegin(); adapter != adapters.cend(); ++adapter) {
        for (const int index : adapter->qualcommLan) {
            const auto &host = interfaces[index].mac;
            awaitingDetails |= sendRequest(qualcomm.fd, index, host, adapter.key(),
                                           {homePlugEtherType, networkRequest, 0});
            awaitingDetails |= sendRequest(qualcomm.fd, index, host, adapter.key(),
                                           {homePlugEtherType, networkRequest, 1});
        }
        for (const int index : adapter->broadcom) {
            awaitingDetails |= sendRequest(broadcom.fd, index, interfaces[index].mac, adapter.key(),
                                           {mediaxtreamEtherType, stationInfoRequest, 2, stationInfoPayload});
            awaitingDetails |= sendRequest(broadcom.fd, index, interfaces[index].mac, adapter.key(),
                                           {mediaxtreamEtherType, broadcomNetworkRequest, 2, broadcomNetworkPayload});
        }
    }
    if (awaitingDetails && !receiveReplies(inputs, interfaces, [&](const Reply &reply) {
            auto sender = adapters.find(reply.source);
            if (sender == adapters.end()) {
                return;
            }
            if (reply.protocol == mediaxtreamEtherType && reply.type == stationInfoRequest + 1
                && sender->broadcom.contains(reply.interfaceIndex)) {
                const auto firmware = readBroadcomFirmware(reply.payload);
                if (!firmware.isEmpty() && sender->firmware.isEmpty()) {
                    sender->firmware = firmware;
                }
            }
            if (reply.protocol == mediaxtreamEtherType && reply.type == broadcomNetworkRequest + 1
                && sender->broadcom.contains(reply.interfaceIndex)) {
                sender->networkIds.unite(readBroadcomNetworkIds(reply.payload));
            }
            if (reply.protocol != homePlugEtherType || reply.type != networkRequest + 1
                || !sender->qualcommLan.contains(reply.interfaceIndex)) {
                return;
            }
            if (const auto networks = readMemberships(reply.payload, reply.version)) {
                sender->membershipReplies.insert(reply.interfaceIndex);
                for (const auto &network : *networks) {
                    if (!network.networkId.isEmpty()) {
                        adapters[reply.source].networkIds.insert(network.networkId);
                    }
                    for (const auto &member : network.members) {
                        if (member == reply.source || member == interfaces[reply.interfaceIndex].mac) {
                            continue;
                        }
                        auto &adapter = adapters[member];
                        adapter.powerline.insert(reply.interfaceIndex);
                        if (!network.networkId.isEmpty()) {
                            adapter.networkIds.insert(network.networkId);
                        }
                    }
                }
            }
        })) {
        return fail(readError);
    }

    bool awaitingAdapterInfo = false;
    bool membershipIncomplete = false;
    for (auto adapter = adapters.cbegin(); adapter != adapters.cend(); ++adapter) {
        membershipIncomplete |= adapter->qualcommLan != adapter->membershipReplies;
        if (adapter->alias.isEmpty()) {
            for (const int index : adapter->lan | adapter->powerline) {
                awaitingAdapterInfo |= sendRequest(qualcomm.fd, index, interfaces[index].mac, adapter.key(),
                                                   {homePlugEtherType, hfidRequest, 1, hfidPayload});
            }
        }
        if (adapter->firmware.isEmpty() && adapter->broadcom.isEmpty()) {
            for (const int index : adapter->powerline) {
                awaitingAdapterInfo |= sendRequest(qualcomm.fd, index, interfaces[index].mac, adapter.key(),
                                                   {homePlugEtherType, versionRequest, 0});
            }
        }
    }
    if (awaitingAdapterInfo && !receiveReplies(inputs, interfaces, [&](const Reply &reply) {
            auto adapter = adapters.find(reply.source);
            if (reply.protocol != homePlugEtherType || adapter == adapters.end()) {
                return;
            }
            if (reply.type == hfidRequest + 1 && adapter->alias.isEmpty()
                && (adapter->lan.contains(reply.interfaceIndex) || adapter->powerline.contains(reply.interfaceIndex))) {
                adapter->alias = readUserAlias(reply.payload);
            }
            if (reply.type == versionRequest + 1 && reply.version == 0
                && adapter->firmware.isEmpty() && adapter->powerline.contains(reply.interfaceIndex)) {
                if (const auto firmware = readFirmware(reply.payload); firmware && !firmware->isEmpty()) {
                    adapter->firmware = *firmware;
                }
            }
        })) {
        return fail(readError);
    }

    QStringList notes;
    if (!partialInterfaces.isEmpty()) {
        notes.append(QStringLiteral("Suche auf %1 war eingeschränkt.").arg(partialInterfaces.join(QStringLiteral(", "))));
    }
    if (membershipIncomplete) {
        notes.append(QStringLiteral("Mindestens ein LAN-Adapter lieferte keine auswertbare Netzliste."));
    }
    return printResult({{QStringLiteral("devices"), deviceList(adapters, interfaces)},
                        {QStringLiteral("note"), notes.join(u' ')}});
}
}

int main(int argc, char *argv[])
{
    if (argc > 2) {
        return fail(QStringLiteral("Wähle höchstens eine LAN-Schnittstelle."));
    }
    const auto requestedInterface = argc == 2 ? QString::fromLocal8Bit(argv[1]) : QString{};
    QMap<int, Interface> interfaces;
    for (const auto &interface : ethernetInterfaces()) {
        if (!requestedInterface.isEmpty() && interface.name() != requestedInterface) {
            continue;
        }
        const auto mac = QByteArray::fromHex(interface.hardwareAddress().toLatin1());
        if (interface.index() > 0 && isDeviceAddress(mac)) {
            interfaces.insert(interface.index(), {interface.name(), mac});
        }
    }
    if (interfaces.isEmpty()) {
        return fail(QStringLiteral("Keine aktive LAN-Schnittstelle gefunden. Verbinde den Rechner per Ethernet."));
    }

    return scanPowerline(std::move(interfaces));
}
