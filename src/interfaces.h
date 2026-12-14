#pragma once

#include <QNetworkInterface>

#include <algorithm>

inline QList<QNetworkInterface> ethernetInterfaces()
{
    auto interfaces = QNetworkInterface::allInterfaces();
    interfaces.removeIf([](const QNetworkInterface &interface) {
        return interface.type() != QNetworkInterface::Ethernet
            || !interface.flags().testFlag(QNetworkInterface::IsUp)
            || !interface.flags().testFlag(QNetworkInterface::IsRunning);
    });
    std::sort(interfaces.begin(), interfaces.end(), [](const auto &left, const auto &right) {
        return left.name() < right.name();
    });
    return interfaces;
}
