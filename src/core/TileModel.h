// TileModel.h - live-tile data model for the Start screen
//
// A tile is a pinned app with a size:
//   Small  = 1 x 2 units (a small square-ish tile)
//   Medium = 2 x 2 units (the classic CASPIAN medium tile)
//   Wide   = 4 x 2 units (wide tile)
// The model keeps one ordered list of tiles. `reflow(columnUnits)` runs a
// first-fit packer that assigns every tile a (row, col) position on a grid
// `columnUnits` wide; QML animates tiles to their new position. This is
// what makes the layout reflow automatically between portrait and
// landscape / phone and desktop.
//
// Persistence: ~/.config/caspian-shell/layout.json (atomic write).
#pragma once

#include <QAbstractListModel>
#include <QtQml/QQmlEngine> // QML_ELEMENT macro
#include <QColor>
#include <QJsonObject>
#include <QList>
#include <QRect>

class TileModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT

    // Grid width in unit cells (portrait phone: 6, landscape/desktop: 8+).
    Q_PROPERTY(int columnUnits READ columnUnits WRITE setColumnUnits
               NOTIFY columnUnitsChanged FINAL)
    // Unit cell size in pixels; QML derives tile sizes from it.
    Q_PROPERTY(int unitSize READ unitSize WRITE setUnitSize
               NOTIFY unitSizeChanged FINAL)
    // Lowest occupied row band + 1, i.e. how tall the packed grid is.
    // QML reads this to size the scrollable area.
    // Bumped on every pin/unpin/resize/reorder so QML bindings that call
    // isPinned() re-evaluate.
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged FINAL)
    Q_PROPERTY(int maxBottomUnits READ maxBottomUnits
               NOTIFY columnUnitsChanged FINAL)

public:
    enum TileType { Small = 0, Medium = 1, Wide = 2, Folder = 3 };
    Q_ENUM(TileType)

    enum Roles {
        AppIdRole = Qt::UserRole + 1,
        NameRole,
        IconRole,
        TileTypeRole,
        AccentRole,
        ColumnRole,        // packed grid column
        RowRole,           // packed grid row
        WidthUnitsRole,
        HeightUnitsRole,
        GroupHeaderRole,   // group title shown above wide tiles / group starts
        FolderAppsRole,    // folder: list of {appId, name, icon, accent}
    };
    Q_ENUM(Roles)

    explicit TileModel(QObject *parent = nullptr);

    // QAbstractListModel
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    // Editing API (Q_INVOKABLE from QML)
    Q_INVOKABLE bool addTile(const QString &appId, const QString &name,
                             const QString &icon, int type,
                             const QColor &accent,
                             const QString &groupHeader = QString());
    Q_INVOKABLE bool removeTile(const QString &appId);
    Q_INVOKABLE bool moveTile(int fromRow, int toRow); // reorders, repacks
    Q_INVOKABLE void loadFromApps(const QVariantList &apps); // bulk init
    Q_INVOKABLE int indexForPosition(int row, int col) const; // drop target
    Q_INVOKABLE int tileCount() const { return m_tiles.size(); }
    Q_INVOKABLE bool isPinned(const QString &appId) const;
    Q_INVOKABLE bool setTileType(int row, int type); // resize, repacks
    // Folders (Windows Phone style): dropping tile `srcRow` on `dstRow` groups
    // them. Dropping on an existing folder adds the app to it. Folders hold up
    // to kMaxFolderApps apps.
    Q_INVOKABLE bool mergeTiles(int srcRow, int dstRow);
    Q_INVOKABLE bool removeFromFolder(int folderRow, int childIndex);
    Q_INVOKABLE bool renameFolder(int row, const QString &name);
    static constexpr int kMaxFolderApps = 9;
    // Free placement: put tile `index` with its top-left cell at (row, col).
    // The first manual placement "freezes" every tile at its current cell, so
    // gaps stay where the user left them; tiles pinned later flow into the
    // first free spot. Returns false (nothing changes) if the target is
    // occupied. `autoArrange()` drops all fixed positions and re-packs.
    Q_INVOKABLE bool placeTile(int index, int row, int col);
    Q_INVOKABLE void autoArrange();
    Q_INVOKABLE bool hasFixedTiles() const;
    int revision() const { return m_revision; }

    int columnUnits() const { return m_columnUnits; }
    void setColumnUnits(int units);
    int unitSize() const { return m_unitSize; }
    void setUnitSize(int px);
    int maxBottomUnits() const { return m_maxBottomUnits; }

    // Persistence
    Q_INVOKABLE bool save(const QString &path) const;
    Q_INVOKABLE bool load(const QString &path);

signals:
    void columnUnitsChanged();
    void unitSizeChanged();
    void revisionChanged();
    // The persisted layout changed (pin, unpin, resize, reorder).
    void modified();

private:
    struct Child {
        QString appId;
        QString name;
        QString icon;
        QColor accent;
    };

    struct Tile {
        QString appId;
        QString name;
        QString icon;
        int type = Medium;
        QColor accent;
        QString groupHeader;
        int row = 0;     // filled by reflow()
        int col = 0;
        bool fixed = false;   // user-placed: reflow() keeps it at fixedRow/fixedCol
        int fixedRow = 0;
        int fixedCol = 0;
        QList<Child> children;  // only for Folder tiles
    };

    struct Packed {
        Tile tile;
        QRect rect;
    };

    void reflow();
    void touch(bool persist = true);
    static int widthUnits(int type) { return type == Small ? 1 : (type == Wide ? 4 : 2); }
    // Small tiles are 1x1 units (two of them stack into one medium slot,
    // exactly like CASPIAN); medium and wide are 2 units tall.
    static int heightUnits(int type) { return type == Small ? 1 : 2; }
    // Apps inside a folder count as pinned so they never appear twice.
    bool findChildApp(const QString &appId, int *row, int *child) const;

    QList<Tile> m_tiles;
    int m_columnUnits = 6;
    int m_unitSize = 60;
    int m_maxBottomUnits = 0;
    int m_revision = 0;
};
