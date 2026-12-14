#include "discovery.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>

#include <cstdlib>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("Stecknetz"));
    Discovery discovery;
    QQmlApplicationEngine engine;

    engine.setInitialProperties({{QStringLiteral("discovery"), QVariant::fromValue(&discovery)}});
    engine.loadFromModule("Stecknetz", "Main");
    if (engine.rootObjects().isEmpty()) {
        return EXIT_FAILURE;
    }

    return app.exec();
}
