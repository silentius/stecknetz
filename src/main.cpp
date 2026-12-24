#include "discovery.h"

#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>

#include <cstdlib>

static QString licenseText(const QString &resource)
{
    QFile file(resource);
    if (!file.open(QIODevice::ReadOnly)) {
        return QCoreApplication::translate("Stecknetz", "Could not read %1.").arg(resource);
    }
    return QString::fromUtf8(file.readAll());
}

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("Stecknetz"));
    QGuiApplication::setDesktopFileName(QStringLiteral("io.github.silentius.stecknetz"));
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/io.github.silentius.stecknetz.svg")));
    Discovery discovery;
    QQmlApplicationEngine engine;

    const QVariantMap licenses{
        {QStringLiteral("qt"), licenseText(QStringLiteral(":/THIRD_PARTY_NOTICES.txt"))},
        {QStringLiteral("lgpl"), licenseText(QStringLiteral(":/LICENSES/LGPL-3.0.txt"))},
        {QStringLiteral("gpl"), licenseText(QStringLiteral(":/LICENSES/GPL-3.0.txt"))},
        {QStringLiteral("mit"), licenseText(QStringLiteral(":/LICENSE"))}
    };
    engine.setInitialProperties({{QStringLiteral("discovery"), QVariant::fromValue(&discovery)},
                                 {QStringLiteral("licenses"), licenses}});
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Stecknetz/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return EXIT_FAILURE;
    }

    return app.exec();
}
