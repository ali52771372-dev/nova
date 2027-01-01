// TileModel.cpp - see TileModel.h
#include "TileModel.h"

#include <QDateTime>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QTimer>
#include <QHash>
#include <algorithm>

namespace {
QColor legacyDefaultTileColor(const QString &appId, const QColor &stored)
{
    // Migrate the old one-colour Start layout to the per-app CASPIAN palette.
    // Any colour explicitly chosen by the user is preserved.
    // The current shell has no per-tile colour editor yet, so built-in app
    // identities always use their defined brand colour on load.
    static const QHash<QString, QColor> palette = {
        { QStringLiteral("caspian-clock.desktop"), QColor("#0078D7") },
        { QStringLiteral("caspian-contacts.desktop"), QColor("#00A6A6") },
        { QStringLiteral("caspian-files.desktop"), QColor("#D6A500") },
        { QStringLiteral("caspian-gallery.desktop"), QColor("#8755B5") },
        { QStringLiteral("caspian-messages.desktop"), QColor("#107C10") },
        { QStringLiteral("caspian-monitor.desktop"), QColor("#52677D") },
        { QStringLiteral("caspian-notes.desktop"), QColor("#498A45") },
        { QStringLiteral("caspian:phone"), QColor("#0078D7") },
        { QStringLiteral("caspian:settings"), QColor("#52677D") }
    };
    return palette.value(appId, stored.isValid() ? stored : QColor("#007ac1"));
}
}

TileModel::TileModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int TileModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_tiles.size();
}

QHash<int, QByteArray> TileModel::roleNames() const
{
    static const QHash<int, QByteArray> roles = {
        { AppIdRole,       "appId" },
        { NameRole,        "name" },
        { IconRole,        "icon" },
        { TileTypeRole,    "tileType" },
        { AccentRole,      "accent" },
        { ColumnRole,      "column" },
        { RowRole,         "row" },
        { WidthUnitsRole,  "widthUnits" },
        { HeightUnitsRole, "heightUnits" },
        { GroupHeaderRole, "groupHeader" },
        { FolderAppsRole,  "folderApps" },
    };
    return roles;
}

QVariant TileModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_tiles.size())
        return {};
    const Tile &t = m_tiles.at(index.row());
    switch (role) {
    case AppIdRole:       return t.appId;
    case NameRole:        return t.name;
    case IconRole:        return t.icon;
    case TileTypeRole:    return t.type;
    case AccentRole:      return t.accent;
    case ColumnRole:      return t.col;
    case RowRole:         return t.row;
    case WidthUnitsRole:  return qMin(widthUnits(t.type), m_columnUnits);
    case HeightUnitsRole: return heightUnits(t.type);
    case GroupHeaderRole: return t.groupHeader;
    case FolderAppsRole: {
        QVariantList apps;
        for (const Child &c : t.children) {
            apps.append(QVariantMap{
                { QStringLiteral("appId"), c.appId },
                { QStringLiteral("name"), c.name },
                { QStringLiteral("icon"), c.icon },
                { QStringLiteral("accent"), c.accent },
            });
        }
        return apps;
    }
    }
    return {};
}

void TileModel::setColumnUnits(int units)
{
    units = qBound(2, units, 12);
    if (units == m_columnUnits)
        return;
    m_columnUnits = units;
    reflow();
    emit columnUnitsChanged();
}

void TileModel::setUnitSize(int px)
{
    px = qBound(24, px, 160);
    if (px == m_unitSize)
        return;
    m_unitSize = px;
    emit unitSizeChanged();
}

// First-fit packing: scan tiles in list order, place each one at the first
// free position that fits it (row-major). This mirrors how CASPIAN packs
// tiles into columns and is deterministic, so the layout survives
// restarts and reflows predictably when the grid gets narrower/wider.
void TileModel::touch(bool persist)
{
    ++m_revision;
    emit revisionChanged();
    if (persist)
        emit modified();
}

bool TileModel::findChildApp(const QString &appId, int *row, int *child) const
{
    for (int i = 0; i < m_tiles.size(); ++i) {
        const QList<Child> &kids = m_tiles.at(i).children;
        for (int j = 0; j < kids.size(); ++j) {
            if (kids.at(j).appId == appId) {
                if (row) *row = i;
                if (child) *child = j;
                return true;
            }
        }
    }
    return false;
}

bool TileModel::isPinned(const QString &appId) const
{
    if (findChildApp(appId, nullptr, nullptr))
        return true;
    return std::any_of(m_tiles.cbegin(), m_tiles.cend(),
                       [&](const Tile &t) { return t.appId == appId; });
}

bool TileModel::setTileType(int row, int type)
{
    if (row < 0 || row >= m_tiles.size())
        return false;
    if (m_tiles.at(row).type == Folder)
        return false;   // folders change size only through their contents
    type = qBound(0, type, 2);
    if (m_tiles.at(row).type == type)
        return false;
    m_tiles[row].type = type;
    reflow();
    // reflow() only reports position roles; the type changed too
    const QModelIndex i = index(row, 0);
    emit dataChanged(i, i, { TileTypeRole, WidthUnitsRole, HeightUnitsRole });
    touch();
    return true;
}

void TileModel::reflow()
{
    // occupancy: row -> set of occupied unit columns (as a bitmask string)
    QHash<int, quint64> occupied; // rows x up to 64 unit columns
    auto fits = [&](int row, int col, int h, int w) {
        if (col + w > m_columnUnits)
            return false;
        for (int r = row; r < row + h; ++r) {
            const quint64 bits = occupied.value(r, 0);
            const quint64 mask = ((quint64(1) << w) - 1) << col;
            if (bits & mask)
                return false;
        }
        return true;
    };
    auto mark = [&](int row, int col, int h, int w) {
        for (int r = row; r < row + h; ++r)
            occupied[r] = occupied.value(r, 0) | (((quint64(1) << w) - 1) << col);
    };

    int deepestRow = 0;

    // Phase 1: user-placed (fixed) tiles keep their cell. If one no longer
    // fits (grid got narrower, overlap) it silently falls back to flowing.
    for (Tile &t : m_tiles) {
        if (!t.fixed)
            continue;
        const int w = qMin(widthUnits(t.type), m_columnUnits);
        const int h = heightUnits(t.type);
        const int col = qBound(0, t.fixedCol, m_columnUnits - w);
        const int row = qMax(0, t.fixedRow);
        if (fits(row, col, h, w)) {
            t.row = row;
            t.col = col;
            mark(row, col, h, w);
            deepestRow = qMax(deepestRow, row + h);
        } else {
            t.fixed = false;
        }
    }

    // Phase 2: everything else flows first-fit around the fixed tiles.
    for (Tile &t : m_tiles) {
        if (t.fixed)
            continue;
        // A Wide tile (4 units) on a 2- or 3-column grid could never be
        // placed and the search below would spin forever: clamp it.
        const int w = qMin(widthUnits(t.type), m_columnUnits);
        const int h = heightUnits(t.type);
        int row = 0;
        for (;; row += h) {
            bool placed = false;
            for (int col = 0; col + w <= m_columnUnits; ++col) {
                if (fits(row, col, h, w)) {
                    t.row = row;
                    t.col = col;
                    mark(row, col, h, w);
                    placed = true;
                    break;
                }
            }
            if (placed)
                break;
            // Nothing fits in this band; advance one full tile band. Small
            // tiles (h=1) therefore scan every row and pack densely.
        }
        deepestRow = qMax(deepestRow, t.row + heightUnits(t.type));
    }
    if (deepestRow != m_maxBottomUnits) {
        m_maxBottomUnits = deepestRow;
        emit columnUnitsChanged(); // carries maxBottomUnits to QML
    }

    if (!m_tiles.isEmpty()) {
        const QModelIndex topLeft = index(0, 0);
        const QModelIndex bottomRight = index(m_tiles.size() - 1, 0);
        emit dataChanged(topLeft, bottomRight,
                         { ColumnRole, RowRole, WidthUnitsRole, HeightUnitsRole });
    }
}

bool TileModel::hasFixedTiles() const
{
    return std::any_of(m_tiles.cbegin(), m_tiles.cend(),
                       [](const Tile &t) { return t.fixed; });
}

bool TileModel::placeTile(int index, int row, int col)
{
    if (index < 0 || index >= m_tiles.size())
        return false;
    const Tile &moving = m_tiles.at(index);
    const int w = qMin(widthUnits(moving.type), m_columnUnits);
    const int h = heightUnits(moving.type);
    col = qBound(0, col, m_columnUnits - w);

    // Do not let a stray drop push the grid far below the other tiles.
    int bottom = 0;
    for (int i = 0; i < m_tiles.size(); ++i)
        if (i != index)
            bottom = qMax(bottom, m_tiles.at(i).row + heightUnits(m_tiles.at(i).type));
    row = qBound(0, row, bottom + 2);

    // Occupied by another tile?
    for (int i = 0; i < m_tiles.size(); ++i) {
        if (i == index)
            continue;
        const Tile &o = m_tiles.at(i);
        const int ow = qMin(widthUnits(o.type), m_columnUnits);
        const int oh = heightUnits(o.type);
        const bool overlap = col < o.col + ow && o.col < col + w
                          && row < o.row + oh && o.row < row + h;
        if (overlap)
            return false;
    }

    // Freeze the whole layout at its current positions, then move one tile.
    for (Tile &t : m_tiles) {
        t.fixed = true;
        t.fixedRow = t.row;
        t.fixedCol = t.col;
    }
    m_tiles[index].fixedRow = row;
    m_tiles[index].fixedCol = col;
    reflow();
    touch();
    return true;
}

void TileModel::autoArrange()
{
    for (Tile &t : m_tiles)
        t.fixed = false;
    reflow();
    touch();
}

bool TileModel::addTile(const QString &appId, const QString &name,
                        const QString &icon, int type,
                        const QColor &accent, const QString &groupHeader)
{
    if (isPinned(appId))
        return false;

    Tile t;
    t.appId = appId;
    t.name = name;
    t.icon = icon;
    t.type = qBound(0, type, 2);
    t.accent = accent.isValid() ? accent : QColor(0, 122, 179);
    t.groupHeader = groupHeader;

    const int at = m_tiles.isEmpty() ? 0 : m_tiles.size();
    beginInsertRows(QModelIndex(), at, at);
    m_tiles.append(t);
    endInsertRows();
    reflow();
    touch();
    return true;
}

bool TileModel::removeTile(const QString &appId)
{
    int folderRow = 0, childIndex = 0;
    if (findChildApp(appId, &folderRow, &childIndex))
        return removeFromFolder(folderRow, childIndex);
    for (int i = 0; i < m_tiles.size(); ++i) {
        if (m_tiles.at(i).appId == appId) {
            beginRemoveRows(QModelIndex(), i, i);
            m_tiles.removeAt(i);
            endRemoveRows();
            reflow();
            touch();
            return true;
        }
    }
    return false;
}

bool TileModel::moveTile(int fromRow, int toRow)
{
    if (fromRow < 0 || fromRow >= m_tiles.size()
        || toRow < 0 || toRow >= m_tiles.size() || fromRow == toRow)
        return false;
    // beginMoveRows() takes the position BEFORE which the row lands, in
    // coordinates that do not count the row being moved: moving up uses
    // toRow, moving down uses toRow + 1. Getting this wrong corrupts the
    // proxy/view state silently.
    const int dest = toRow > fromRow ? toRow + 1 : toRow;
    if (!beginMoveRows(QModelIndex(), fromRow, fromRow, QModelIndex(), dest))
        return false;
    m_tiles.move(fromRow, toRow);
    endMoveRows();
    // A drag onto another tile is an explicit ordering gesture. Clear
    // manual coordinates so the new list order can repack the full layout.
    for (Tile &tile : m_tiles)
        tile.fixed = false;
    reflow();
    touch();
    return true;
}

void TileModel::loadFromApps(const QVariantList &apps)
{
    beginResetModel();
    m_tiles.clear();
    for (const QVariant &v : apps) {
        const QJsonObject o = v.toJsonObject();
        Tile t;
        t.appId = o.value(QLatin1String("appId")).toString();
        t.name = o.value(QLatin1String("name")).toString();
        t.icon = o.value(QLatin1String("icon")).toString();
        t.type = o.value(QLatin1String("type")).toInt(Medium);
        t.accent = legacyDefaultTileColor(t.appId, QColor(
            o.value(QLatin1String("accent")).toString(QStringLiteral("#007ac1"))));
        t.groupHeader = o.value(QLatin1String("group")).toString();
        if (!t.appId.isEmpty())
            m_tiles.append(t);
    }
    endResetModel();
    reflow();
}

int TileModel::indexForPosition(int row, int col) const
{
    // The tile that currently occupies (row, col), or -1. Used by the
    // drag-and-drop handler to pick a drop target.
    for (int i = 0; i < m_tiles.size(); ++i) {
        const Tile &t = m_tiles.at(i);
        const int w = qMin(widthUnits(t.type), m_columnUnits);
        if (row >= t.row && row < t.row + heightUnits(t.type)
            && col >= t.col && col < t.col + w)
            return i;
    }
    return -1;
}

bool TileModel::mergeTiles(int srcRow, int dstRow)
{
    if (srcRow == dstRow || srcRow < 0 || dstRow < 0
        || srcRow >= m_tiles.size() || dstRow >= m_tiles.size())
        return false;
    const Tile src = m_tiles.at(srcRow);
    if (src.type == Folder)
        return false;   // folders do not nest

    Child c{ src.appId, src.name, src.icon, src.accent };
    Tile &dst = m_tiles[dstRow];
    if (dst.type == Folder) {
        if (dst.children.size() >= kMaxFolderApps)
            return false;
        dst.children.append(c);
    } else {
        Tile folder;
        folder.type = Folder;
        folder.appId = QStringLiteral("folder:%1").arg(QDateTime::currentMSecsSinceEpoch());
        folder.name = tr("Folder");
        folder.accent = dst.accent;
        folder.row = dst.row;
        folder.col = dst.col;
        folder.fixed = dst.fixed;
        folder.fixedRow = dst.fixedRow;
        folder.fixedCol = dst.fixedCol;
        folder.children = { Child{ dst.appId, dst.name, dst.icon, dst.accent }, c };
        m_tiles[dstRow] = folder;
    }
    // the dragged tile is now inside the folder: drop its own slot
    beginRemoveRows(QModelIndex(), srcRow, srcRow);
    m_tiles.removeAt(srcRow);
    endRemoveRows();
    reflow();
    const QModelIndex i = index(dstRow < srcRow ? dstRow : dstRow - 1, 0);
    emit dataChanged(i, i, { AppIdRole, NameRole, FolderAppsRole, TileTypeRole,
                             WidthUnitsRole, HeightUnitsRole });
    touch();
    return true;
}

bool TileModel::removeFromFolder(int folderRow, int childIndex)
{
    if (folderRow < 0 || folderRow >= m_tiles.size())
        return false;
    Tile &folder = m_tiles[folderRow];
    if (folder.type != Folder || childIndex < 0 || childIndex >= folder.children.size())
        return false;

    const Child out = folder.children.takeAt(childIndex);
    if (folder.children.size() >= 2) {
        // still a folder: refresh its preview
        const QModelIndex i = index(folderRow, 0);
        emit dataChanged(i, i, { FolderAppsRole });
    } else if (folder.children.size() == 1) {
        // one app left: the folder turns back into a plain tile
        const Child last = folder.children.first();
        folder.type = Medium;
        folder.appId = last.appId;
        folder.name = last.name;
        folder.icon = last.icon;
        folder.accent = last.accent;
        folder.children.clear();
        const QModelIndex i = index(folderRow, 0);
        emit dataChanged(i, i, { AppIdRole, NameRole, IconRole, TileTypeRole,
                                 AccentRole, WidthUnitsRole, HeightUnitsRole,
                                 FolderAppsRole });
    } else {
        // empty folder: remove it
        beginRemoveRows(QModelIndex(), folderRow, folderRow);
        m_tiles.removeAt(folderRow);
        endRemoveRows();
    }

    // the app leaves the folder and gets its own tile at the end
    Tile t;
    t.appId = out.appId;
    t.name = out.name;
    t.icon = out.icon;
    t.type = Medium;
    t.accent = out.accent;
    const int at = m_tiles.size();
    beginInsertRows(QModelIndex(), at, at);
    m_tiles.append(t);
    endInsertRows();
    reflow();
    touch();
    return true;
}

bool TileModel::renameFolder(int row, const QString &name)
{
    if (row < 0 || row >= m_tiles.size() || m_tiles.at(row).type != Folder)
        return false;
    const QString n = name.trimmed().left(40);
    if (n.isEmpty() || n == m_tiles.at(row).name)
        return false;
    m_tiles[row].name = n;
    const QModelIndex i = index(row, 0);
    emit dataChanged(i, i, { NameRole });
    touch();
    return true;
}

bool TileModel::save(const QString &path) const
{
    QJsonArray arr;
    for (const Tile &t : m_tiles) {
        QJsonArray kids;
        for (const Child &c : t.children) {
            kids.append(QJsonObject{
                { QLatin1String("appId"), c.appId },
                { QLatin1String("name"), c.name },
                { QLatin1String("icon"), c.icon },
                { QLatin1String("accent"), c.accent.name(QColor::HexRgb) },
            });
        }
        arr.append(QJsonObject{
            { QLatin1String("children"), kids },
            { QLatin1String("appId"), t.appId },
            { QLatin1String("name"), t.name },
            { QLatin1String("icon"), t.icon },
            { QLatin1String("type"), t.type },
            { QLatin1String("accent"), t.accent.name(QColor::HexRgb) },
            { QLatin1String("group"), t.groupHeader },
            { QLatin1String("fixed"), t.fixed },
            { QLatin1String("row"), t.fixed ? t.fixedRow : t.row },
            { QLatin1String("col"), t.fixed ? t.fixedCol : t.col },
        });
    }
    const QJsonDocument doc(arr);

    // Atomic write: write to a QSaveFile first, then commit. A crash or
    // power loss mid-write can never truncate the real layout file.
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    file.write(doc.toJson(QJsonDocument::Compact));
    return file.commit();
}

bool TileModel::load(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isArray())
        return false;

    beginResetModel();
    m_tiles.clear();
    for (const QJsonValue &v : doc.array()) {
        const QJsonObject o = v.toObject();
        Tile t;
        t.appId = o.value(QLatin1String("appId")).toString();
        t.name = o.value(QLatin1String("name")).toString();
        t.icon = o.value(QLatin1String("icon")).toString();
        t.type = qBound(0, o.value(QLatin1String("type")).toInt(Medium), 3);
        t.accent = QColor(o.value(QLatin1String("accent")).toString(
            QStringLiteral("#007ac1")));
        t.groupHeader = o.value(QLatin1String("group")).toString();
        t.fixed = o.value(QLatin1String("fixed")).toBool(false);
        t.fixedRow = qMax(0, o.value(QLatin1String("row")).toInt(0));
        t.fixedCol = qMax(0, o.value(QLatin1String("col")).toInt(0));
        for (const QJsonValue &kv : o.value(QLatin1String("children")).toArray()) {
            const QJsonObject ko = kv.toObject();
            const QString kid = ko.value(QLatin1String("appId")).toString();
            if (!kid.isEmpty() && t.children.size() < kMaxFolderApps)
                t.children.append(Child{ kid,
                    ko.value(QLatin1String("name")).toString(),
                    ko.value(QLatin1String("icon")).toString(),
                    QColor(ko.value(QLatin1String("accent")).toString(QStringLiteral("#007ac1"))) });
        }
        if (t.type == Folder && t.children.isEmpty())
            continue;
        if (!t.appId.isEmpty())
            m_tiles.append(t);
    }
    endResetModel();
    reflow();
    touch(false);
    return true;
}
