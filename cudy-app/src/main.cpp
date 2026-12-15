#include "routerbackend.h"

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("CudySignal"));
    QCoreApplication::setApplicationName(QStringLiteral("CudySignal"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("Cudy Signal"));
    QQuickWindow::setTextRenderType(QQuickWindow::TextRenderType::NativeTextRendering);
    app.setWindowIcon(QIcon(QStringLiteral(":/Cudy_Signal_Icon.png")));

    RouterBackend backend;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("router"), &backend);
    engine.loadFromModule(QStringLiteral("CudySignal"), QStringLiteral("Main"));
    if (engine.rootObjects().isEmpty()) return 1;
    return app.exec();
}
