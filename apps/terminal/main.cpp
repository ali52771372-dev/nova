#include <QGuiApplication>
#include <QCoreApplication>
#include <qqml.h>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QUrl>

#include "../../src/terminal/TerminalView.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("caspian"));
    app.setApplicationName(QStringLiteral("caspian-terminal"));
    app.setApplicationVersion(QStringLiteral("0.1.0"));

    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE"))
        QQuickStyle::setStyle(QStringLiteral("Material"));

    qmlRegisterType<TerminalView>("CASPIAN.Terminal", 1, 0, "TerminalView");

    QQmlApplicationEngine engine;
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed,
                     &app, []() { QCoreApplication::exit(1); },
                     Qt::QueuedConnection);
    engine.load(QUrl(QStringLiteral("qrc:/terminal/Terminal.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;

    for (QObject *object : engine.rootObjects()) {
        if (auto *window = qobject_cast<QQuickWindow *>(object))
            window->setPersistentGraphics(true);
    }
    return app.exec();
}
