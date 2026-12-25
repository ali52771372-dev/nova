// tst_iconprovider.cpp - icon lookup and the white-silhouette transform.
#include <QtTest/QtTest>
#include <QImage>
#include <QPainter>
#include <QTemporaryDir>

#include "IconProvider.h"

class TestIconProvider : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void silhouetteKeepsAlphaAndWhitensColour();
    void darkDetailsBecomeCutouts();
    void flatBackgroundBecomesGlyph();
    void detectsTransparentBackground();
    void findsHicolorAndAbsolutePaths();
    void missingIconGivesNullImage();
};

static QImage roundIcon()
{
    QImage img(64, 64, QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(QColor(200, 30, 30));
    p.setPen(Qt::NoPen);
    p.drawEllipse(8, 8, 48, 48);
    return img;
}

void TestIconProvider::silhouetteKeepsAlphaAndWhitensColour()
{
    const QImage s = IconProvider::toSilhouette(roundIcon());
    QCOMPARE(qAlpha(s.pixel(32, 32)), 255);
    QCOMPARE(qRed(s.pixel(32, 32)), 255);
    QCOMPARE(qGreen(s.pixel(32, 32)), 255);
    QCOMPARE(qAlpha(s.pixel(0, 0)), 0);
}

void TestIconProvider::darkDetailsBecomeCutouts()
{
    QImage img = roundIcon();                 // red body
    QPainter p(&img);
    p.setBrush(Qt::black);
    p.setPen(Qt::NoPen);
    p.drawRect(28, 28, 8, 8);                 // black "key"
    p.end();
    const QImage s = IconProvider::toSilhouette(img);
    QCOMPARE(qAlpha(s.pixel(32, 32)), 0);     // key is a hole
    QCOMPARE(qAlpha(s.pixel(44, 44)), 255);   // body stays white
}

void TestIconProvider::flatBackgroundBecomesGlyph()
{
    QImage img(64, 64, QImage::Format_ARGB32);
    img.fill(QColor(40, 160, 90));
    QPainter p(&img);
    p.setBrush(Qt::white);
    p.setPen(Qt::NoPen);
    p.drawEllipse(20, 20, 24, 24);
    p.end();
    const QImage g = IconProvider::removeFlatBackground(img);
    QVERIFY(!g.isNull());
    QCOMPARE(qAlpha(g.pixel(2, 2)), 0);
    QCOMPARE(qAlpha(g.pixel(32, 32)), 255);
    // a uniform square has nothing to extract
    QImage solid(64, 64, QImage::Format_ARGB32);
    solid.fill(Qt::blue);
    QVERIFY(IconProvider::removeFlatBackground(solid).isNull());
}

void TestIconProvider::detectsTransparentBackground()
{
    QVERIFY(IconProvider::hasTransparentBackground(roundIcon()));
    QImage full(64, 64, QImage::Format_ARGB32);
    full.fill(QColor(10, 120, 200));
    QVERIFY(!IconProvider::hasTransparentBackground(full));
}

void TestIconProvider::findsHicolorAndAbsolutePaths()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(QDir().mkpath(dir.path() + "/icons/hicolor/128x128/apps"));
    const QString file = dir.path() + "/icons/hicolor/128x128/apps/myapp.png";
    QVERIFY(roundIcon().save(file));
    qputenv("XDG_DATA_DIRS", dir.path().toUtf8());
    qputenv("XDG_DATA_HOME", (dir.path() + "/none").toUtf8());

    QCOMPARE(IconProvider::findIconFile("myapp"), file);
    QCOMPARE(IconProvider::findIconFile(file), file);

    IconProvider prov;
    QSize sz;
    const QImage img = prov.requestImage("myapp?mono", &sz, QSize(64, 64));
    QVERIFY(!img.isNull());
    QCOMPARE(qRed(img.pixel(32, 32)), 255);   // silhouetted
    QCOMPARE(qBlue(img.pixel(32, 32)), 255);
}

void TestIconProvider::missingIconGivesNullImage()
{
    qputenv("XDG_DATA_DIRS", "/nonexistent");
    IconProvider prov;
    QSize sz;
    QVERIFY(prov.requestImage("definitely-not-an-icon-xyz", &sz, QSize(64, 64)).isNull());
}

QTEST_MAIN(TestIconProvider)
#include "tst_iconprovider.moc"
