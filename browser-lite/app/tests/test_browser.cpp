// Navigation tests: load, tap a link, back, forward. Uses local file:// pages.
#include "../src/browser.h"

#include <QFileInfo>
#include <QSignalSpy>
#include <QTest>

class TestBrowser : public QObject
{
    Q_OBJECT

private:
    static QString pageDir() { return qEnvironmentVariable("CASPIAN_TEST_PAGES"); }

    // Centre of the first text item whose string contains `needle`.
    static bool centreOf(const QVariantList &texts, const QString &needle, double &cx, double &cy)
    {
        for (const QVariant &v : texts) {
            const QVariantMap m = v.toMap();
            if (m.value("s").toString().contains(needle)) {
                cx = m.value("x").toDouble() + m.value("w").toDouble() / 2;
                cy = m.value("y").toDouble() + m.value("h").toDouble() / 2;
                return true;
            }
        }
        return false;
    }

    static void waitLoaded(Browser &b)
    {
        QSignalSpy spy(&b, &Browser::pageChanged);
        for (int i = 0; i < 200 && (b.loading() || spy.isEmpty()); ++i)
            QTest::qWait(10);
    }

private slots:
    void loadsTitleAndItems()
    {
        Browser b(qEnvironmentVariable("CASPIAN_TEST_FONT"), QString());
        b.navigate(QUrl::fromLocalFile(pageDir() + "/index.html").toString());
        waitLoaded(b);
        QVERIFY(b.error().isEmpty());
        QCOMPARE(b.title(), QStringLiteral("صفحه آزمایشی"));
        QVERIFY(!b.texts().isEmpty());
        QVERIFY(b.pageHeight() > 0);
        QVERIFY(!b.canBack());
    }

    void tapLinkThenBackAndForward()
    {
        Browser b(qEnvironmentVariable("CASPIAN_TEST_FONT"), QString());
        const QString first = QUrl::fromLocalFile(pageDir() + "/index.html").toString();
        b.navigate(first);
        waitLoaded(b);

        double cx = 0, cy = 0;
        QVERIFY(centreOf(b.texts(), "صفحه دوم", cx, cy));
        b.clickAt(cx, cy);
        waitLoaded(b);
        QVERIFY(b.address().endsWith("page2.html"));
        QVERIFY(b.canBack());
        QCOMPARE(b.title(), QStringLiteral("Second"));

        b.back();
        waitLoaded(b);
        QVERIFY(b.address().endsWith("index.html"));
        QVERIFY(b.canForward());

        b.forward();
        waitLoaded(b);
        QVERIFY(b.address().endsWith("page2.html"));
    }

    void tapOnEmptyAreaDoesNothing()
    {
        Browser b(qEnvironmentVariable("CASPIAN_TEST_FONT"), QString());
        b.navigate(QUrl::fromLocalFile(pageDir() + "/index.html").toString());
        waitLoaded(b);
        const QString before = b.address();
        b.clickAt(470, 780);
        QTest::qWait(50);
        QCOMPARE(b.address(), before);
    }

    void unsupportedSchemeIsReported()
    {
        Browser b(qEnvironmentVariable("CASPIAN_TEST_FONT"), QString());
        b.navigate("ftp://example.com/file");
        QVERIFY(!b.error().isEmpty());
    }
};

QTEST_MAIN(TestBrowser)
#include "test_browser.moc"
