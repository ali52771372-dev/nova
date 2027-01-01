// tst_tilemodel.cpp - unit tests for the tile packer / model.
// Build with CASPIAN_BUILD_TESTS=ON, run via ctest.
#include <QtTest/QtTest>
#include <QDir>
#include <QFile>

#include "TileModel.h"

class TestTileModel : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void packsMediumTilesRowMajor();
    void reflowsOnNarrowerGrid();
    void wideTileGoesToNextBandWhenBlocked();
    void smallTilesPackDensely();
    void moveReordersAndRepaks();
    void removeAndRepack();
    void jsonRoundTrip();
    void wideTileOnNarrowGridDoesNotHang();
    void pinUnpinResizeAndSignals();
    void placeAnywhereKeepsGaps();
    void placeOnOccupiedCellFails();
    void fixedPositionsPersistAndAutoArrangeResets();
    void dropOnTileCreatesFolder();
    void dropOnFolderAddsApp();
    void folderDissolvesWhenOneAppLeft();
    void folderAppsStayPinnedAndSurviveRestart();
    void folderCapacityAndNoNesting();
    void loadsFolderFromLayoutFile();

private:
    QVariantMap app(const QString &id, int type) const;
};

QVariantMap TestTileModel::app(const QString &id, int type) const
{
    return QVariantMap{
        { "appId", id }, { "name", id }, { "icon", QString() },
        { "type", type }, { "accent", QStringLiteral("#0078d7") },
    };
}

void TestTileModel::packsMediumTilesRowMajor()
{
    TileModel m;
    m.setColumnUnits(6);
    m.loadFromApps({ app("a", TileModel::Medium), app("b", TileModel::Medium) });
    QCOMPARE(m.indexForPosition(0, 0), 0);
    QCOMPARE(m.indexForPosition(0, 2), 1);
    QCOMPARE(m.indexForPosition(0, 4), -1);
    QCOMPARE(m.maxBottomUnits(), 2);
}

void TestTileModel::reflowsOnNarrowerGrid()
{
    TileModel m;
    m.loadFromApps({ app("a", TileModel::Medium), app("b", TileModel::Medium) });
    m.setColumnUnits(2);
    // each medium tile needs the full row; they must stack vertically
    QCOMPARE(m.indexForPosition(0, 0), 0);
    QCOMPARE(m.indexForPosition(2, 0), 1);
    QCOMPARE(m.maxBottomUnits(), 4);
}

void TestTileModel::wideTileGoesToNextBandWhenBlocked()
{
    TileModel m;
    m.setColumnUnits(6);
    m.loadFromApps({ app("a", TileModel::Wide) });   // 4x2
    QCOMPARE(m.indexForPosition(0, 0), 0);
    // a second wide tile does not fit beside it (4+4 > 6): next band
    m.addTile("b", "b", QString(), TileModel::Wide, QColor("#0078d7"));
    QCOMPARE(m.indexForPosition(2, 0), 1);
}

void TestTileModel::smallTilesPackDensely()
{
    TileModel m;
    m.setColumnUnits(6);
    m.loadFromApps({ app("a", TileModel::Small), app("b", TileModel::Small) });
    // small tiles are 1x1: two of them sit side by side on row 0
    QCOMPARE(m.indexForPosition(0, 0), 0);
    QCOMPARE(m.indexForPosition(0, 1), 1);
    QCOMPARE(m.maxBottomUnits(), 1);
}

void TestTileModel::moveReordersAndRepaks()
{
    TileModel m;
    m.setColumnUnits(6);
    m.loadFromApps({ app("a", TileModel::Medium), app("b", TileModel::Medium),
                     app("c", TileModel::Medium) });
    QVERIFY(m.moveTile(0, 2));            // a -> after c
    QCOMPARE(m.data(m.index(0, 0), TileModel::AppIdRole).toString(), QStringLiteral("b"));
    QCOMPARE(m.data(m.index(2, 0), TileModel::AppIdRole).toString(), QStringLiteral("a"));
}

void TestTileModel::removeAndRepack()
{
    TileModel m;
    m.setColumnUnits(6);
    m.loadFromApps({ app("a", TileModel::Medium), app("b", TileModel::Medium) });
    QVERIFY(m.removeTile("a"));
    QCOMPARE(m.indexForPosition(0, 2), -1);
    // b was index 1; after removing "a" it is index 0 and repacks to (0,0)
    QCOMPARE(m.indexForPosition(0, 0), 0);
}

void TestTileModel::jsonRoundTrip()
{
    TileModel m;
    m.setColumnUnits(6);
    m.loadFromApps({ app("a", TileModel::Wide), app("b", TileModel::Small) });
    const QString path = QDir::temp().filePath("caspian-tile-test.json");
    QVERIFY(m.save(path));

    TileModel r;
    QVERIFY(r.load(path));
    QCOMPARE(r.rowCount(), 2);
    QCOMPARE(r.data(r.index(0, 0), TileModel::AppIdRole).toString(), QStringLiteral("a"));
    QCOMPARE(r.data(r.index(0, 0), TileModel::TileTypeRole).toInt(), TileModel::Wide);
    QCOMPARE(r.data(r.index(1, 0), TileModel::TileTypeRole).toInt(), TileModel::Small);
    QFile::remove(path);
}

void TestTileModel::wideTileOnNarrowGridDoesNotHang()
{
    // Regression: a 4-unit Wide tile on a 2/3-column grid used to loop
    // forever in the packer.
    TileModel m;
    m.setColumnUnits(3);
    m.loadFromApps({ app("a", TileModel::Wide), app("b", TileModel::Medium) });
    QCOMPARE(m.rowCount(), 2);
    QCOMPARE(m.indexForPosition(0, 0), 0);
    QVERIFY(m.maxBottomUnits() >= 4);
}

void TestTileModel::pinUnpinResizeAndSignals()
{
    TileModel m;
    m.setColumnUnits(6);
    QSignalSpy modified(&m, &TileModel::modified);
    QSignalSpy rev(&m, &TileModel::revisionChanged);

    QVERIFY(!m.isPinned("a"));
    QVERIFY(m.addTile("a", "A", "", TileModel::Medium, QColor("#0078d7")));
    QVERIFY(m.isPinned("a"));
    QVERIFY(!m.addTile("a", "A", "", TileModel::Medium, QColor()));  // no dupes
    QCOMPARE(modified.count(), 1);

    QVERIFY(m.setTileType(0, TileModel::Wide));
    QCOMPARE(m.maxBottomUnits(), 2);
    QVERIFY(!m.setTileType(0, TileModel::Wide));                      // no-op
    QVERIFY(!m.setTileType(5, TileModel::Small));                     // bad row

    QVERIFY(m.removeTile("a"));
    QVERIFY(!m.isPinned("a"));
    QCOMPARE(m.tileCount(), 0);
    QCOMPARE(m.maxBottomUnits(), 0);
    QCOMPARE(modified.count(), 3);
    QVERIFY(rev.count() >= 3);
}

void TestTileModel::placeAnywhereKeepsGaps()
{
    TileModel m;
    m.setColumnUnits(6);
    m.loadFromApps({ app("a", TileModel::Medium), app("b", TileModel::Medium) });
    QVERIFY(!m.hasFixedTiles());
    // move "b" far down: nothing may flow into the gap above it
    QVERIFY(m.placeTile(1, 4, 3));
    QVERIFY(m.hasFixedTiles());
    QCOMPARE(m.indexForPosition(0, 0), 0);          // "a" stayed
    QCOMPARE(m.indexForPosition(4, 3), 1);          // "b" is where it was dropped
    QCOMPARE(m.indexForPosition(2, 2), -1);         // gap stays empty
    QCOMPARE(m.maxBottomUnits(), 6);
    // a tile pinned later flows into the first free spot, not on top of others
    QVERIFY(m.addTile("c", "C", "", TileModel::Medium, QColor("#0078d7")));
    QCOMPARE(m.indexForPosition(0, 2), 2);
    // column is clamped so a medium tile never leaves the grid
    QVERIFY(m.placeTile(2, 8, 5));
    QCOMPARE(m.indexForPosition(8, 4), 2);
}

void TestTileModel::placeOnOccupiedCellFails()
{
    TileModel m;
    m.setColumnUnits(6);
    m.loadFromApps({ app("a", TileModel::Medium), app("b", TileModel::Medium) });
    QVERIFY(!m.placeTile(1, 1, 1));                 // overlaps "a"
    QVERIFY(!m.hasFixedTiles());                    // nothing changed
    QVERIFY(!m.placeTile(9, 0, 0));                 // bad index
}

void TestTileModel::fixedPositionsPersistAndAutoArrangeResets()
{
    TileModel m;
    m.setColumnUnits(6);
    m.loadFromApps({ app("a", TileModel::Medium), app("b", TileModel::Small) });
    QVERIFY(m.placeTile(1, 6, 5));                  // row 6 is clamped to 4
    const QString path = QDir::temp().filePath("caspian-tile-fixed-test.json");
    QVERIFY(m.save(path));

    TileModel r;
    r.setColumnUnits(6);
    QVERIFY(r.load(path));
    QVERIFY(r.hasFixedTiles());
    QCOMPARE(r.indexForPosition(4, 5), 1);       // row clamped to bottom+2

    // narrower grid: the tile is clamped, not lost
    r.setColumnUnits(4);
    QVERIFY(r.indexForPosition(4, 3) == 1);

    r.autoArrange();
    QVERIFY(!r.hasFixedTiles());
    QCOMPARE(r.indexForPosition(0, 2), 1);          // packed next to "a" again
    QFile::remove(path);
}


void TestTileModel::dropOnTileCreatesFolder()
{
    TileModel m;
    m.addTile(QStringLiteral("a"), QStringLiteral("A"), QString(), 1, QColor("#111111"));
    m.addTile(QStringLiteral("b"), QStringLiteral("B"), QString(), 1, QColor("#222222"));
    QVERIFY(m.mergeTiles(1, 0));
    QCOMPARE(m.tileCount(), 1);
    QCOMPARE(m.data(m.index(0, 0), TileModel::TileTypeRole).toInt(), int(TileModel::Folder));
    QVERIFY(m.isPinned(QStringLiteral("a")));
    QVERIFY(m.isPinned(QStringLiteral("b")));
    QCOMPARE(m.data(m.index(0, 0), TileModel::FolderAppsRole).toList().size(), 2);
    QVERIFY(!m.addTile(QStringLiteral("a"), QStringLiteral("A"), QString(), 1, QColor()));
}

void TestTileModel::dropOnFolderAddsApp()
{
    TileModel m;
    m.addTile(QStringLiteral("a"), QStringLiteral("A"), QString(), 1, QColor());
    m.addTile(QStringLiteral("b"), QStringLiteral("B"), QString(), 1, QColor());
    m.addTile(QStringLiteral("c"), QStringLiteral("C"), QString(), 1, QColor());
    QVERIFY(m.mergeTiles(1, 0));      // a + b -> folder at row 0, c at row 1
    QVERIFY(m.mergeTiles(1, 0));      // c onto folder
    QCOMPARE(m.tileCount(), 1);
    QCOMPARE(m.data(m.index(0, 0), TileModel::FolderAppsRole).toList().size(), 3);
}

void TestTileModel::folderDissolvesWhenOneAppLeft()
{
    TileModel m;
    m.addTile(QStringLiteral("a"), QStringLiteral("A"), QString(), 1, QColor());
    m.addTile(QStringLiteral("b"), QStringLiteral("B"), QString(), 1, QColor());
    QVERIFY(m.mergeTiles(1, 0));
    QVERIFY(m.removeFromFolder(0, 0));         // take "a" out: folder gone, b remains
    QCOMPARE(m.tileCount(), 2);
    QCOMPARE(m.data(m.index(0, 0), TileModel::AppIdRole).toString(), QStringLiteral("b"));
    QCOMPARE(m.data(m.index(0, 0), TileModel::TileTypeRole).toInt(), int(TileModel::Medium));
    QCOMPARE(m.data(m.index(1, 0), TileModel::AppIdRole).toString(), QStringLiteral("a"));
}

void TestTileModel::folderAppsStayPinnedAndSurviveRestart()
{
    const QString path = QDir::temp().filePath(QStringLiteral("caspian-tiles-test.json"));
    {
        TileModel m;
        m.addTile(QStringLiteral("a"), QStringLiteral("A"), QString(), 1, QColor());
        m.addTile(QStringLiteral("b"), QStringLiteral("B"), QString(), 1, QColor());
        m.mergeTiles(1, 0);
        QVERIFY(m.renameFolder(0, QStringLiteral("Games")));
        QVERIFY(m.save(path));
    }
    TileModel r;
    QVERIFY(r.load(path));
    QCOMPARE(r.tileCount(), 1);
    QCOMPARE(r.data(r.index(0, 0), TileModel::NameRole).toString(), QStringLiteral("Games"));
    QVERIFY(r.isPinned(QStringLiteral("b")));
    QVERIFY(!r.addTile(QStringLiteral("b"), QStringLiteral("B"), QString(), 1, QColor()));
    QFile::remove(path);
}

void TestTileModel::folderCapacityAndNoNesting()
{
    TileModel m;
    for (int i = 0; i < TileModel::kMaxFolderApps + 2; ++i)
        m.addTile(QStringLiteral("app%1").arg(i), QStringLiteral("x"), QString(), 1, QColor());
    // build a folder from the first tile
    // the first merge creates a folder with two apps, so eight merges fill it
    for (int i = 1; i < TileModel::kMaxFolderApps; ++i)
        QVERIFY(m.mergeTiles(1, 0));
    QCOMPARE(m.data(m.index(0, 0), TileModel::FolderAppsRole).toList().size(), TileModel::kMaxFolderApps);
    // one more app is refused, and a folder cannot be dropped into another
    const int before = m.tileCount();
    QVERIFY(!m.mergeTiles(1, 0));
    QCOMPARE(m.tileCount(), before);
    QVERIFY(!m.mergeTiles(0, 1));
}


void TestTileModel::loadsFolderFromLayoutFile()
{
    const QString path = QDir::temp().filePath(QStringLiteral("caspian-layout-fixture.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"([{"appId":"folder:1","name":"Games","icon":"","type":3,"accent":"#0078d7",)"
            R"("group":"","fixed":false,"row":0,"col":0,"children":[)"
            R"({"appId":"caspian-notes.desktop","name":"Notes","icon":"","accent":"#498A45"},)"
            R"({"appId":"caspian-files.desktop","name":"Files","icon":"","accent":"#D6A500"}]},)"
            R"({"appId":"caspian-gallery.desktop","name":"Gallery","icon":"","type":1,"accent":"#8755B5",)"
            R"("group":"","fixed":false,"row":0,"col":2,"children":[]}])");
    f.close();
    TileModel m;
    QVERIFY(m.load(path));
    QCOMPARE(m.tileCount(), 2);
    QCOMPARE(m.data(m.index(0, 0), TileModel::TileTypeRole).toInt(), int(TileModel::Folder));
    QCOMPARE(m.data(m.index(0, 0), TileModel::FolderAppsRole).toList().size(), 2);
    QFile::remove(path);
}

QTEST_MAIN(TestTileModel)
#include "tst_tilemodel.moc"
