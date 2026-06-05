#include "gui/lyrics/LyricsWidget.h"

#include "gui/window/window_z_order.h"
#include "ui_LyricsWidget.h"

#include <QAbstractSlider>
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QMouseEvent>
#include <QScreen>
#include <QScrollBar>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QSize>
#include <QSlider>
#include <QTextBrowser>
#include <QTextDocument>
#include <QToolButton>
#include <QUrl>

#include <algorithm>

namespace MaidWhisper::Gui
{
LyricsWidget::LyricsWidget(QWidget* Parent)
    : QWidget(Parent)
    , Ui(std::make_unique<Ui::LyricsWidget>())
{
    Ui->setupUi(this);
    Ui->LyricsSurfaceFrame->setAttribute(Qt::WA_StyledBackground, true);

    ApplyWindowBehavior();
    LoadStyleSheet();
    SetupControls();
}

LyricsWidget::~LyricsWidget() = default;

void LyricsWidget::SetSegments(const std::vector<QString>& NewSegments)
{
    Segments           = NewSegments;
    HighlightedSegment = 0;
    SetAutoScrollEnabled(true);

    RefreshLyricsHtml();
}

void LyricsWidget::SetHighlightedSegment(int NewHighlightedSegment)
{
    if (Segments.empty())
    {
        return;
    }

    if (NewHighlightedSegment < 0)
    {
        HighlightedSegment = 0;
    }
    else if (NewHighlightedSegment >= static_cast<int>(Segments.size()))
    {
        HighlightedSegment = static_cast<int>(Segments.size()) - 1;
    }
    else
    {
        HighlightedSegment = NewHighlightedSegment;
    }

    RefreshLyricsHtml();
}

void LyricsWidget::SetFontSize(int FontSize)
{
    LyricsFontSize = std::clamp(FontSize, 12, 40);
    const QSignalBlocker SliderSignalBlocker(Ui->LyricsFontSizeSlider);
    Ui->LyricsFontSizeSlider->setValue(LyricsFontSize);
    ApplyDocumentStyleSheet();
    RefreshLyricsHtml();
}

int LyricsWidget::GetSegmentCount() const
{
    return static_cast<int>(Segments.size());
}

void LyricsWidget::ShowNearPoint(const QPoint& GlobalPosition)
{
    constexpr int PopupGap = 16;
    constexpr int Margin   = 12;

    bUseDefaultPositionOnNextShow = false;
    adjustSize();

    QScreen* Screen = QGuiApplication::screenAt(GlobalPosition);
    if (Screen == nullptr)
    {
        Screen = QGuiApplication::primaryScreen();
    }

    QPoint TargetPosition(GlobalPosition.x() + PopupGap, GlobalPosition.y());
    if (Screen != nullptr)
    {
        const QRect AvailableGeometry = Screen->availableGeometry();
        if (TargetPosition.x() + width() > AvailableGeometry.right() - Margin)
        {
            TargetPosition.setX(GlobalPosition.x() - width() - PopupGap);
        }

        const int MinimumX = AvailableGeometry.left() + Margin;
        const int MinimumY = AvailableGeometry.top() + Margin;
        const int MaximumX = std::max(MinimumX, AvailableGeometry.right() - width() - Margin);
        const int MaximumY = std::max(MinimumY, AvailableGeometry.bottom() - height() - Margin);
        TargetPosition.setX(std::clamp(TargetPosition.x(), MinimumX, MaximumX));
        TargetPosition.setY(std::clamp(TargetPosition.y(), MinimumY, MaximumY));
    }

    move(TargetPosition);
    show();
    BringToFront();
}

void LyricsWidget::SetAlwaysOnTop(bool bShouldStayOnTop)
{
    if (bAlwaysOnTop == bShouldStayOnTop)
    {
        return;
    }

    const bool bWasVisible = isVisible();
    bAlwaysOnTop = bShouldStayOnTop;
    ApplyWindowBehavior();
    if (bWasVisible)
    {
        show();
        BringToFront();
    }
}

void LyricsWidget::BringToFront()
{
    WindowZOrder::RaiseWithoutActivating(*this);
}

void LyricsWidget::mouseMoveEvent(QMouseEvent* Event)
{
    if (bIsDragging && (Event->buttons() & Qt::LeftButton))
    {
        move(Event->globalPosition().toPoint() - DragOffset);
        Event->accept();
        return;
    }

    QWidget::mouseMoveEvent(Event);
}

void LyricsWidget::mousePressEvent(QMouseEvent* Event)
{
    if (Event->button() == Qt::LeftButton)
    {
        WindowZOrder::RaiseAndActivate(*this);
    }

    if (Event->button() == Qt::LeftButton && bCanStartDrag(Event->position().toPoint()))
    {
        bIsDragging = true;
        DragOffset  = Event->globalPosition().toPoint() - frameGeometry().topLeft();
        Event->accept();
        return;
    }

    QWidget::mousePressEvent(Event);
}

void LyricsWidget::mouseReleaseEvent(QMouseEvent* Event)
{
    if (Event->button() == Qt::LeftButton)
    {
        bIsDragging = false;
    }

    QWidget::mouseReleaseEvent(Event);
}

void LyricsWidget::showEvent(QShowEvent* Event)
{
    QWidget::showEvent(Event);
    if (bUseDefaultPositionOnNextShow)
    {
        MoveToDefaultPosition();
    }
}

void LyricsWidget::ApplyWindowBehavior()
{
    Qt::WindowFlags Flags = Qt::Tool | Qt::FramelessWindowHint;
    if (bAlwaysOnTop)
    {
        Flags |= Qt::WindowStaysOnTopHint;
    }

    setWindowFlags(Flags);
    setAttribute(Qt::WA_ShowWithoutActivating, true);
    setAttribute(Qt::WA_TranslucentBackground, true);
}

void LyricsWidget::LoadStyleSheet()
{
    QFile StyleFile(QStringLiteral(":/styles/LyricsWidget.qss"));
    if (StyleFile.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        setStyleSheet(QString::fromUtf8(StyleFile.readAll()));
    }

    QFile DocumentStyleFile(QStringLiteral(":/styles/LyricsDocument.css"));
    if (DocumentStyleFile.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        LyricsDocumentStyleSheet = QString::fromUtf8(DocumentStyleFile.readAll());
        ApplyDocumentStyleSheet();
    }
}

void LyricsWidget::ApplyDocumentStyleSheet()
{
    Ui->LyricsTextBrowser->document()->setDefaultStyleSheet(
        LyricsDocumentStyleSheet
        + QStringLiteral("\nbody, p.segment, p.segment a { font-size: %1px; }\n").arg(LyricsFontSize));
}

void LyricsWidget::SetupControls()
{
    const QSize ControlIconSize(18, 18);

    Ui->CloseButton->setIcon(QIcon(QStringLiteral(":/icons/close.svg")));
    Ui->CloseButton->setIconSize(ControlIconSize);
    Ui->DecreaseFontSizeButton->setIcon(QIcon(QStringLiteral(":/icons/minus.svg")));
    Ui->DecreaseFontSizeButton->setIconSize(ControlIconSize);
    Ui->IncreaseFontSizeButton->setIcon(QIcon(QStringLiteral(":/icons/plus.svg")));
    Ui->IncreaseFontSizeButton->setIconSize(ControlIconSize);
    Ui->ReturnToCurrentSegmentButton->setIcon(QIcon(QStringLiteral(":/icons/chevron-up.svg")));
    Ui->ReturnToCurrentSegmentButton->setIconSize(ControlIconSize);
    Ui->LyricsFontSizeSlider->setValue(LyricsFontSize);
    Ui->LyricsTextBrowser->setOpenLinks(false);
    Ui->LyricsTextBrowser->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    connect(Ui->CloseButton, &QToolButton::clicked, this, &QWidget::close);
    connect(Ui->DecreaseFontSizeButton, &QToolButton::clicked, this, [this]()
    {
        Ui->LyricsFontSizeSlider->setValue(Ui->LyricsFontSizeSlider->value() - 1);
    });
    connect(Ui->IncreaseFontSizeButton, &QToolButton::clicked, this, [this]()
    {
        Ui->LyricsFontSizeSlider->setValue(Ui->LyricsFontSizeSlider->value() + 1);
    });
    connect(Ui->LyricsFontSizeSlider, &QSlider::valueChanged, this, [this](int FontSize)
    {
        SetFontSize(FontSize);
        emit FontSizeChanged(LyricsFontSize);
    });
    connect(Ui->ReturnToCurrentSegmentButton, &QToolButton::clicked, this, [this]()
    {
        SetAutoScrollEnabled(true);
        ScrollToHighlightedSegment();
    });
    connect(Ui->LyricsTextBrowser->verticalScrollBar(), &QAbstractSlider::actionTriggered, this, [this](int Action)
    {
        if (Action != QAbstractSlider::SliderNoAction)
        {
            SetAutoScrollEnabled(false);
        }
    });
    connect(Ui->LyricsTextBrowser, &QTextBrowser::anchorClicked, this, [this](const QUrl& Url)
    {
        if (Url.scheme() != QStringLiteral("segment"))
        {
            return;
        }

        bool      bIsValidSegmentIndex = false;
        const int SegmentIndex         = Url.path().toInt(&bIsValidSegmentIndex);
        if (!bIsValidSegmentIndex || SegmentIndex < 0 || SegmentIndex >= static_cast<int>(Segments.size()))
        {
            return;
        }

        SetAutoScrollEnabled(true);
        emit SegmentJumpRequested(SegmentIndex);
    });
}

void LyricsWidget::MoveToDefaultPosition()
{
    const QScreen* Screen = QGuiApplication::primaryScreen();
    if (Screen == nullptr)
    {
        return;
    }

    const QRect AvailableGeometry = Screen->availableGeometry();
    const int   Margin            = 24;
    const int   TargetX           = AvailableGeometry.right() - width() - Margin;
    const int   TargetY           = AvailableGeometry.center().y() - (height() / 2);

    move(TargetX, TargetY);
}

void LyricsWidget::SetAutoScrollEnabled(bool bEnabled)
{
    bAutoScrollEnabled = bEnabled;
    Ui->ReturnToCurrentSegmentButton->setVisible(!bAutoScrollEnabled);
}

void LyricsWidget::RefreshLyricsHtml()
{
    QScrollBar* ScrollBar          = Ui->LyricsTextBrowser->verticalScrollBar();
    const int   PreviousScrollValue = ScrollBar->value();

    QString Html;
    Html += QStringLiteral("<html><body>");

    for (int SegmentIndex = 0; SegmentIndex < static_cast<int>(Segments.size()); ++SegmentIndex)
    {
        Html += BuildSegmentHtml(Segments[SegmentIndex], SegmentIndex);
    }

    Html += QStringLiteral("</body></html>");

    Ui->LyricsTextBrowser->setHtml(Html);
    if (bAutoScrollEnabled)
    {
        ScrollToHighlightedSegment();
        return;
    }

    ScrollBar->setValue(std::clamp(PreviousScrollValue, ScrollBar->minimum(), ScrollBar->maximum()));
}

void LyricsWidget::ScrollToHighlightedSegment()
{
    Ui->LyricsTextBrowser->scrollToAnchor(QStringLiteral("segment_%1").arg(HighlightedSegment));
}

QString LyricsWidget::BuildSegmentHtml(const QString& Segment, int SegmentIndex) const
{
    const QString EscapedSegment = Segment.toHtmlEscaped();
    const bool    bIsActive      = SegmentIndex == HighlightedSegment;
    const bool    bIsPast        = SegmentIndex < HighlightedSegment;
    const QString ClassName      = bIsActive ? QStringLiteral("active") : (bIsPast ? QStringLiteral("past") : QStringLiteral("upcoming"));

    return QStringLiteral("<a name=\"segment_%1\"></a><p class=\"segment %2\"><a href=\"segment:%1\">%3</a></p>")
        .arg(SegmentIndex)
        .arg(ClassName, EscapedSegment);
}

bool LyricsWidget::bCanStartDrag(const QPoint& Position) const
{
    constexpr int DragZoneHeight = 54;

    if (Position.y() > DragZoneHeight)
    {
        return false;
    }

    const QWidget* TargetWidget = childAt(Position);
    while (TargetWidget != nullptr)
    {
        if (qobject_cast<const QToolButton*>(TargetWidget) != nullptr)
        {
            return false;
        }

        TargetWidget = TargetWidget->parentWidget();
    }

    return true;
}
}
