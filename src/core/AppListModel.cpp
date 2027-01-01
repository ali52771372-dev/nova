// AppListModel.cpp - see AppListModel.h
#include "AppListModel.h"

#include <algorithm>

AppListModel::AppListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int AppListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_apps.size();
}

QHash<int, QByteArray> AppListModel::roleNames() const
{
    static const QHash<int, QByteArray> roles = {
        { AppIdRole,  "appId" },
        { NameRole,   "name" },
        { IconRole,   "icon" },
        { SectionRole, "section" },
        { UpdateRole, "updateVersion" },
    };
    return roles;
}

QVariant AppListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_apps.size())
        return {};
    const App &a = m_apps.at(index.row());
    switch (role) {
    case AppIdRole: return a.appId;
    case NameRole:  return a.name;
    case IconRole:  return a.icon;
    case SectionRole: return a.section;
    case UpdateRole: return a.updateVersion;
    }
    return {};
}

void AppListModel::setApps(const QVariantList &apps)
{
    beginResetModel();
    m_apps.clear();
    for (const QVariant &v : apps) {
        const QVariantMap m = v.toMap();
        App a;
        a.appId = m.value(QStringLiteral("appId")).toString();
        a.name = m.value(QStringLiteral("name")).toString();
        a.icon = m.value(QStringLiteral("icon")).toString();
        a.updateVersion = m.value(QStringLiteral("updateVersion")).toString();
        if (a.appId.isEmpty() || a.name.isEmpty())
            continue;
        // Group under the first letter; non-letters fall into "#".
        const QChar first = a.name.at(0).toUpper();
        a.section = first.isLetterOrNumber() ? QString(first) : QStringLiteral("#");
        m_apps.append(a);
    }
    std::sort(m_apps.begin(), m_apps.end(), [](const App &l, const App &r) {
        return l.name.compare(r.name, Qt::CaseInsensitive) < 0;
    });
    endResetModel();
    emit countChanged();
}

QVariantMap AppListModel::get(int row) const
{
    QVariantMap m;
    if (row < 0 || row >= m_apps.size())
        return m;
    const App &a = m_apps.at(row);
    m.insert(QStringLiteral("appId"), a.appId);
    m.insert(QStringLiteral("name"), a.name);
    m.insert(QStringLiteral("icon"), a.icon);
    m.insert(QStringLiteral("section"), a.section);
    m.insert(QStringLiteral("updateVersion"), a.updateVersion);
    return m;
}
