// caspian-browser: a small Qt Quick browser on the caspian engine (no WebEngine, no GTK).
//   caspian-browser [address]
// Environment:
//   CASPIAN_BROWSER_FONT       regular TTF used for layout and drawing (default: Selawik)
//   CASPIAN_BROWSER_FONT_BOLD  bold TTF (optional)
//   CASPIAN_BROWSER_SCREENSHOT PNG path: save the first loaded page and quit (for tests)
#include "browser.h"

#include <QCoreApplication>
#include <QDir>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QTimer>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName("caspian-browser");

    const QString defaultFont = "/usr/share/caspian-browser-lite/fonts/Selawik-Regular.ttf";
    const QString regular = qEnvironmentVariable("CASPIAN_BROWSER_FONT", defaultFont);
    const QString bold = qEnvironmentVariable("CASPIAN_BROWSER_FONT_BOLD",
                                              "/usr/share/caspian-browser-lite/fonts/Selawik-Bold.ttf");

    Browser browser(regular, bold);
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("Browser", &browser);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     []() { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.load(QUrl(QStringLiteral("qrc:/caspianbrowser/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;

    // Test hook: save the first finished page as a PNG and exit.
    const QString shot = qEnvironmentVariable("CASPIAN_BROWSER_SCREENSHOT");
    if (!shot.isEmpty()) {
        QObject::connect(&browser, &Browser::pageChanged, &app, [&browser, &engine, shot]() {
            if (browser.loading() || browser.texts().isEmpty())
                return;
            auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
            QTimer::singleShot(300, [win, shot]() {
                if (win) win->grabWindow().save(shot);
                QCoreApplication::exit(0);
            });
        });
    }

    if (argc > 1)
        browser.navigate(QString::fromLocal8Bit(argv[1]));
    return app.exec();
}
