#pragma once

#include "domain/status/app_status.h"

#include <QAbstractListModel>
#include <QSortFilterProxyModel>
#include <QStyledItemDelegate>

#include <vector>

namespace MaidWhisper::Gui
{
class AppLogListModel final : public QAbstractListModel
{
    Q_OBJECT

public:
    enum DataRole
    {
        EventRole = Qt::UserRole + 1,
        TimeTextRole,
        LevelTextRole,
        ScopeTextRole,
        ContextTextRole,
        MessageTextRole,
        PlainTextRole,
        LevelColorRole
    };

    explicit AppLogListModel(QObject* Parent = nullptr);

    int rowCount(const QModelIndex& Parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& Index, int Role = Qt::DisplayRole) const override;

    void SetEvents(const std::vector<Domain::AppLogEvent>& NewEvents);
    void AppendEvent(const Domain::AppLogEvent& Event);
    void ClearEvents();
    QString GetPlainText(int Row) const;

private:
    void TrimToMaximumCount();

    std::vector<Domain::AppLogEvent> Events;
};

class AppLogFilterProxyModel final : public QSortFilterProxyModel
{
    Q_OBJECT

public:
    explicit AppLogFilterProxyModel(QObject* Parent = nullptr);

    void SetLevelFilter(int NewLevelFilter);
    void SetScopeFilter(int NewScopeFilter);
    void SetSearchText(const QString& NewSearchText);

protected:
    bool filterAcceptsRow(int SourceRow, const QModelIndex& SourceParent) const override;

private:
    int     LevelFilter = -1;
    int     ScopeFilter = -1;
    QString SearchText;
};

class AppLogItemDelegate final : public QStyledItemDelegate
{
    Q_OBJECT

public:
    explicit AppLogItemDelegate(QObject* Parent = nullptr);

    void paint(QPainter* Painter, const QStyleOptionViewItem& Option, const QModelIndex& Index) const override;
    QSize sizeHint(const QStyleOptionViewItem& Option, const QModelIndex& Index) const override;
};
}
