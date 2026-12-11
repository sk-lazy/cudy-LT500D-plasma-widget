#include "routerbackend.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("CudySignal"));
    QCoreApplication::setApplicationName(QStringLiteral("CudySignal"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("Cudy Signal"));

    RouterBackend backend;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("router"), &backend);
    engine.loadFromModule(QStringLiteral("CudySignal"), QStringLiteral("Main"));
    if (engine.rootObjects().isEmpty()) return 1;
    return app.exec();
}
