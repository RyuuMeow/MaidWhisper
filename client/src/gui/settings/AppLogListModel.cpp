#include "gui/settings/AppLogListModel.h"

#include <QBrush>
#include <QColor>
#include <QDateTime>
#include <QFont>
#include <QFontMetrics>
#include <QPainter>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QVariant>

#include <algorithm>
#include <cstddef>

namespace MaidWhisper::Gui
{
namespace
{
constexpr int MaxLogEventCount = 500;

QString AppStatusLevelToLogText(Domain::AppStatusLevel Level)
{
    switch (Level)
    {
    case Domain::AppStatusLevel::Ready:
        return QStringLiteral("Ready");
    case Domain::AppStatusLevel::Warning:
        return QStringLiteral("Warning");
    case Domain::AppStatusLevel::Error:
        return QStringLiteral("Error");
    case Domain::AppStatusLevel::Loading:
        return QStringLiteral("Loading");
    }

    return QStringLiteral("Unknown");
}

QString AppStatusScopeToLogText(Domain::AppStatusScope Scope)
{
    switch (Scope)
    {
    case Domain::AppStatusScope::Reading:
        return QStringLiteral("Reading");
    case Domain::AppStatusScope::Backend:
        return QStringLiteral("Backend");
    case Domain::AppStatusScope::Tts:
        return QStringLiteral("TTS");
    case Domain::AppStatusScope::Playback:
        return QStringLiteral("Playback");
    case Domain::AppStatusScope::Capture:
        return QStringLiteral("Capture");
    case Domain::AppStatusScope::ModelLibrary:
        return QStringLiteral("Model");
    case Domain::AppStatusScope::Settings:
        return QStringLiteral("Settings");
    case Domain::AppStatusScope::System:
        return QStringLiteral("System");
    case Domain::AppStatusScope::Debug:
        return QStringLiteral("Debug");
    }

    return QStringLiteral("Unknown");
}

QColor GetLogLevelColor(Domain::AppStatusLevel Level)
{
    switch (Level)
    {
    case Domain::AppStatusLevel::Ready:
        return QColor(QStringLiteral("#87c795"));
    case Domain::AppStatusLevel::Warning:
        return QColor(QStringLiteral("#e0a15f"));
    case Domain::AppStatusLevel::Error:
        return QColor(QStringLiteral("#e07070"));
    case Domain::AppStatusLevel::Loading:
        return QColor(QStringLiteral("#cf7d4b"));
    }

    return QColor(QStringLiteral("#ded9cf"));
}

QString GetLogTimeText(const Domain::AppLogEvent& Event)
{
    return Event.CreatedAt.isValid()
        ? Event.CreatedAt.toLocalTime().toString(QStringLiteral("HH:mm:ss"))
        : QStringLiteral("--:--:--");
}

QString GetLogContextText(const Domain::AppLogEvent& Event)
{
    const QString ContextId = Event.ContextId.trimmed();
    return ContextId.isEmpty() ? QString() : QStringLiteral("[%1]").arg(ContextId);
}

QString BuildPlainLogLine(const Domain::AppLogEvent& Event)
{
    const QString ContextText = GetLogContextText(Event);
    const QString Prefix = QStringLiteral("[%1] %2 %3")
        .arg(
            GetLogTimeText(Event),
            AppStatusLevelToLogText(Event.Level).toUpper().leftJustified(7, QLatin1Char(' ')),
            AppStatusScopeToLogText(Event.Scope).leftJustified(8, QLatin1Char(' ')));

    if (ContextText.isEmpty())
    {
        return QStringLiteral("%1 %2").arg(Prefix, Event.Message);
    }

    return QStringLiteral("%1 %2 %3").arg(Prefix, ContextText, Event.Message);
}
}

AppLogListModel::AppLogListModel(QObject* Parent)
    : QAbstractListModel(Parent)
{
}

int AppLogListModel::rowCount(const QModelIndex& Parent) const
{
    if (Parent.isValid())
    {
        return 0;
    }

    return static_cast<int>(Events.size());
}

QVariant AppLogListModel::data(const QModelIndex& Index, int Role) const
{
    if (!Index.isValid() || Index.row() < 0 || Index.row() >= static_cast<int>(Events.size()))
    {
        return QVariant();
    }

    const Domain::AppLogEvent& Event = Events[static_cast<std::size_t>(Index.row())];
    switch (Role)
    {
    case Qt::DisplayRole:
    case PlainTextRole:
        return BuildPlainLogLine(Event);
    case EventRole:
        return QVariant::fromValue(Event);
    case TimeTextRole:
        return GetLogTimeText(Event);
    case LevelTextRole:
        return AppStatusLevelToLogText(Event.Level).toUpper().leftJustified(7, QLatin1Char(' '));
    case ScopeTextRole:
        return AppStatusScopeToLogText(Event.Scope).leftJustified(8, QLatin1Char(' '));
    case ContextTextRole:
        return GetLogContextText(Event);
    case MessageTextRole:
        return Event.Message;
    case LevelColorRole:
        return GetLogLevelColor(Event.Level);
    default:
        return QVariant();
    }
}

void AppLogListModel::SetEvents(const std::vector<Domain::AppLogEvent>& NewEvents)
{
    beginResetModel();
    Events = NewEvents;
    TrimToMaximumCount();
    endResetModel();
}

void AppLogListModel::AppendEvent(const Domain::AppLogEvent& Event)
{
    if (Events.size() >= MaxLogEventCount)
    {
        beginRemoveRows(QModelIndex(), 0, 0);
        Events.erase(Events.begin());
        endRemoveRows();
    }

    const int NewRow = static_cast<int>(Events.size());
    beginInsertRows(QModelIndex(), NewRow, NewRow);
    Events.push_back(Event);
    endInsertRows();
}

void AppLogListModel::ClearEvents()
{
    beginResetModel();
    Events.clear();
    endResetModel();
}

QString AppLogListModel::GetPlainText(int Row) const
{
    if (Row < 0 || Row >= static_cast<int>(Events.size()))
    {
        return QString();
    }

    return BuildPlainLogLine(Events[static_cast<std::size_t>(Row)]);
}

void AppLogListModel::TrimToMaximumCount()
{
    if (Events.size() <= MaxLogEventCount)
    {
        return;
    }

    Events.erase(Events.begin(), Events.begin() + static_cast<std::ptrdiff_t>(Events.size() - MaxLogEventCount));
}

AppLogFilterProxyModel::AppLogFilterProxyModel(QObject* Parent)
    : QSortFilterProxyModel(Parent)
{
    setDynamicSortFilter(true);
}

void AppLogFilterProxyModel::SetLevelFilter(int NewLevelFilter)
{
    if (LevelFilter == NewLevelFilter)
    {
        return;
    }

    LevelFilter = NewLevelFilter;
    invalidateFilter();
}

void AppLogFilterProxyModel::SetScopeFilter(int NewScopeFilter)
{
    if (ScopeFilter == NewScopeFilter)
    {
        return;
    }

    ScopeFilter = NewScopeFilter;
    invalidateFilter();
}

void AppLogFilterProxyModel::SetSearchText(const QString& NewSearchText)
{
    const QString NormalizedSearchText = NewSearchText.trimmed();
    if (SearchText == NormalizedSearchText)
    {
        return;
    }

    SearchText = NormalizedSearchText;
    invalidateFilter();
}

bool AppLogFilterProxyModel::filterAcceptsRow(int SourceRow, const QModelIndex& SourceParent) const
{
    if (sourceModel() == nullptr)
    {
        return false;
    }

    const QModelIndex SourceIndex = sourceModel()->index(SourceRow, 0, SourceParent);
    const Domain::AppLogEvent Event = SourceIndex.data(AppLogListModel::EventRole).value<Domain::AppLogEvent>();

    if (LevelFilter >= 0 && LevelFilter != static_cast<int>(Event.Level))
    {
        return false;
    }

    if (ScopeFilter >= 0 && ScopeFilter != static_cast<int>(Event.Scope))
    {
        return false;
    }

    if (!SearchText.isEmpty())
    {
        const QString SearchHaystack = QStringLiteral("%1 %2 %3 %4")
            .arg(
                Event.ContextId,
                Event.Message,
                AppStatusLevelToLogText(Event.Level),
                AppStatusScopeToLogText(Event.Scope));
        if (!SearchHaystack.contains(SearchText, Qt::CaseInsensitive))
        {
            return false;
        }
    }

    return true;
}

AppLogItemDelegate::AppLogItemDelegate(QObject* Parent)
    : QStyledItemDelegate(Parent)
{
}

void AppLogItemDelegate::paint(QPainter* Painter, const QStyleOptionViewItem& Option, const QModelIndex& Index) const
{
    Painter->save();

    const bool bIsSelected = (Option.state & QStyle::State_Selected) != 0;
    const bool bIsHovered  = (Option.state & QStyle::State_MouseOver) != 0;
    QColor BackgroundColor = QColor(QStringLiteral("#20201d"));
    if (bIsSelected)
    {
        BackgroundColor = QColor(QStringLiteral("#3a332c"));
    }
    else if (bIsHovered)
    {
        BackgroundColor = QColor(QStringLiteral("#292925"));
    }

    Painter->fillRect(Option.rect, BackgroundColor);

    QFont LogFont = Option.font;
    LogFont.setFamily(QStringLiteral("Cascadia Mono"));
    LogFont.setStyleHint(QFont::Monospace);
    Painter->setFont(LogFont);

    const QFontMetrics FontMetrics(LogFont);
    const int          BaselineY = Option.rect.top() + ((Option.rect.height() - FontMetrics.height()) / 2) + FontMetrics.ascent();
    int                TextX     = Option.rect.left() + 12;

    auto DrawSegment = [&](const QString& Text, const QColor& Color)
    {
        if (Text.isEmpty())
        {
            return;
        }

        Painter->setPen(Color);
        Painter->drawText(TextX, BaselineY, Text);
        TextX += FontMetrics.horizontalAdvance(Text);
    };

    DrawSegment(QStringLiteral("[%1] ").arg(Index.data(AppLogListModel::TimeTextRole).toString()), QColor(QStringLiteral("#77736b")));
    DrawSegment(Index.data(AppLogListModel::LevelTextRole).toString(), Index.data(AppLogListModel::LevelColorRole).value<QColor>());
    DrawSegment(QStringLiteral(" "), QColor(QStringLiteral("#77736b")));
    DrawSegment(Index.data(AppLogListModel::ScopeTextRole).toString(), QColor(QStringLiteral("#a9a39a")));
    DrawSegment(QStringLiteral("  "), QColor(QStringLiteral("#77736b")));

    const QString ContextText = Index.data(AppLogListModel::ContextTextRole).toString();
    if (!ContextText.isEmpty())
    {
        DrawSegment(ContextText + QStringLiteral(" "), QColor(QStringLiteral("#8e8880")));
    }

    DrawSegment(Index.data(AppLogListModel::MessageTextRole).toString(), QColor(QStringLiteral("#d8d4ca")));

    Painter->restore();
}

QSize AppLogItemDelegate::sizeHint(const QStyleOptionViewItem& Option, const QModelIndex& Index) const
{
    QFont LogFont = Option.font;
    LogFont.setFamily(QStringLiteral("Cascadia Mono"));
    LogFont.setStyleHint(QFont::Monospace);
    const QFontMetrics FontMetrics(LogFont);
    const QString PlainText = Index.data(AppLogListModel::PlainTextRole).toString();
    const int     TextWidth = FontMetrics.horizontalAdvance(PlainText) + 28;
    return QSize(std::max(640, TextWidth), FontMetrics.height() + 12);
}
}
