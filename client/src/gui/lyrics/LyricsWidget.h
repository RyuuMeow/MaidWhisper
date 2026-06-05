#pragma once

#include <QPoint>
#include <QString>
#include <QWidget>

#include <memory>
#include <vector>

class QMouseEvent;

namespace Ui
{
class LyricsWidget;
}

namespace MaidWhisper::Gui
{
class LyricsWidget final : public QWidget
{
    Q_OBJECT

public:
    // === Lifecycle ===
    explicit LyricsWidget(QWidget* Parent = nullptr);
    ~LyricsWidget() override;

    // === Content ===
    void SetSegments(const std::vector<QString>& NewSegments);
    void SetHighlightedSegment(int NewHighlightedSegment);
    void SetFontSize(int FontSize);
    int GetSegmentCount() const;
    void ShowNearPoint(const QPoint& GlobalPosition);
    void SetAlwaysOnTop(bool bShouldStayOnTop);
    void BringToFront();

signals:
    void SegmentJumpRequested(int SegmentIndex);
    void FontSizeChanged(int FontSize);

protected:
    // === Events ===
    void mouseMoveEvent(QMouseEvent* Event) override;
    void mousePressEvent(QMouseEvent* Event) override;
    void mouseReleaseEvent(QMouseEvent* Event) override;
    void showEvent(QShowEvent* Event) override;

private:
    // === Setup ===
    void ApplyWindowBehavior();
    void LoadStyleSheet();
    void ApplyDocumentStyleSheet();
    void SetupControls();
    void MoveToDefaultPosition();
    void SetAutoScrollEnabled(bool bEnabled);

    // === Rendering ===
    void RefreshLyricsHtml();
    void ScrollToHighlightedSegment();
    QString BuildSegmentHtml(const QString& Segment, int SegmentIndex) const;

    // === Dragging ===
    bool bCanStartDrag(const QPoint& Position) const;

    // === UI ===
    std::unique_ptr<Ui::LyricsWidget> Ui;

    // === State ===
    std::vector<QString> Segments;
    int                  HighlightedSegment = 0;
    int                  LyricsFontSize      = 20;
    QString              LyricsDocumentStyleSheet;
    bool                 bIsDragging        = false;
    bool                 bAlwaysOnTop       = true;
    bool                 bAutoScrollEnabled = true;
    bool                 bUseDefaultPositionOnNextShow = true;
    QPoint               DragOffset;
};
}
