// AppListModel.h - the "all apps" alphabetical list for the Start menu
//
// Wraps the AppLauncher scan results and exposes them for a ListView with
// section headers (the A/B/C groups of the CASPIAN app list).
#pragma once

#include <QAbstractListModel>
#include <QtQml/QQmlEngine> // QML_ELEMENT macro
#include <QList>

class AppListModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    enum Roles {
        AppIdRole = Qt::UserRole + 1,
        NameRole,
        IconRole,
        SectionRole,   // first letter, upper-cased, for ListView sections
        UpdateRole,    // newer package version waiting in a package folder, or ""
    };
    Q_ENUM(Roles)

    explicit AppListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return m_apps.size(); }

    // apps: QVariantList of {appId, name, icon}; sorted by name.
    Q_INVOKABLE void setApps(const QVariantList &apps);
    Q_INVOKABLE QVariantMap get(int row) const;

signals:
    void countChanged();

private:
    struct App {
        QString appId;
        QString name;
        QString icon;
        QString section;
        QString updateVersion;
    };

    QList<App> m_apps;
};
