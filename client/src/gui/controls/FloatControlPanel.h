#pragma once

#include "domain/model/model_library.h"
#include "domain/reading/reading_restart.h"
#include "domain/reading/reading_session.h"
#include "domain/settings/settings_data.h"
#include "domain/status/app_status.h"
#include "domain/tts/tts_request.h"
#include "parser/text/text_segmenter.h"

#include <QPoint>
#include <QString>
#include <QWidget>

#include <memory>
#include <vector>

class QMouseEvent;
class QResizeEvent;
class QTimer;
class QCloseEvent;
class QFrame;
class QSlider;

namespace Ui
{
class FloatControlPanel;
}

namespace MaidWhisper::Gui
{
class FloatControlPanel final : public QWidget
{
    Q_OBJECT

public:
    // === Lifecycle ===
    explicit FloatControlPanel(QWidget* Parent = nullptr);
    ~FloatControlPanel() override;

    // === Playback State ===
    void SetPlaybackStatus(Domain::PlaybackStatus Status);
    void SetProgress(qint64 PositionMs, qint64 DurationMs);
    void ResetProgress(qint64 PositionMs = 0, qint64 DurationMs = 1);
    void AllowNextProgressJump();
    void SetLyricsVisible(bool bIsVisible);
    void SetModelLibraryEntries(const std::vector<Domain::CharacterLibraryEntry>& Entries);
    void SetAppStatus(const Domain::AppStatusSnapshot& Snapshot);
    void RestorePanelState(const Domain::PanelStateSettings& State);
    Domain::PanelStateSettings GetPanelState() const;
    void SetAlwaysOnTop(bool bShouldStayOnTop);
    void BringToFront();
    void BringToFrontAndActivate();
    QString GetCurrentCharacterId() const;
    QString GetCurrentCharacterPersonality() const;
    QString GetCurrentLanguageCode() const;
    Domain::TtsSynthesisOptions GetCurrentSynthesisOptions() const;
    Parser::SegmentationLevel GetCurrentSegmentationLevel() const;
    bool bCurrentCharacterHasCompleteLanguage(const QString& LanguageCode) const;
    QString ApplyTextLanguageHint(const QString& Text, const QString& LanguageStrategy);
    void ShowNearPoint(const QPoint& GlobalPosition);

signals:
    void PlayPauseRequested();
    void RewindRequested();
    void ForwardRequested();
    void ProgressPreviewRequested(double Ratio);
    void ProgressSeekRequested(double Ratio);
    void PlaybackRateChanged(double PlaybackRate);
    void VolumeChanged(double Volume);
    void MutedChanged(bool bIsMuted);
    void SplitModeChanged(MaidWhisper::Parser::SegmentationLevel Level, const QString& ModeId);
    void CharacterSelectionChanged(const QString& CharacterId);
    void LanguageSelectionChanged(const QString& LanguageCode);
    void ToneSelectionChanged(const QString& ToneId);
    void SynthesisOptionsChanged(const MaidWhisper::Domain::TtsSynthesisOptions& Options);
    void SynthesisSelectionChangeRequested(
        MaidWhisper::Domain::ReadingSelectionChange Change,
        const MaidWhisper::Domain::TtsSynthesisOptions& Options);
    void LyricsToggled();
    void ClipboardImportRequested();
    void SettingsRequested();
    void ContinueReadingRequested();
    void RetryCurrentSegmentRequested();
    void RetryBackendRequested();
    void ApplyPendingSelectionRequested();
    void PanelClosed();

protected:
    // === Events ===
    void closeEvent(QCloseEvent* Event) override;
    void mouseMoveEvent(QMouseEvent* Event) override;
    void mousePressEvent(QMouseEvent* Event) override;
    void mouseReleaseEvent(QMouseEvent* Event) override;
    void resizeEvent(QResizeEvent* Event) override;
    void showEvent(QShowEvent* Event) override;
    bool eventFilter(QObject* Watched, QEvent* Event) override;

private:
    // === Setup ===
    void ApplyWindowBehavior();
    void LoadStyleSheet();
    void SetupControls();
    void MoveToDefaultPosition();

    // === Control State ===
    void UpdatePlayPauseButton();
    void PopulateCharacterOptions();
    void PopulateSplitModeOptions();
    void PopulateLanguageOptions();
    void PopulateToneOptions();
    void SelectPreferredLanguageForCurrentCharacter();
    void UpdateStatusIndicator();
    void SetupVolumeControls();
    void ShowVolumePopup();
    void HideVolumePopupSoon();
    void HideVolumePopupIfIdle();
    void SetMutedState(bool bNewMuted);
    void SetVolumeValue(int NewVolumeValue);
    void UpdateVolumeButton();
    void EmitSelectedPlaybackRate();
    void EmitCurrentSplitMode();
    void EmitProgressSeek(int SliderValue);
    void BeginProgressSeek();
    void QueueProgressSeek(int SliderValue);
    void FinishProgressSeek();
    void EmitCurrentCharacterSelection();
    void EmitCurrentLanguageSelection();
    void EmitCurrentToneSelection();
    void EmitCurrentSynthesisOptions();
    Domain::TtsSynthesisOptions BuildCurrentSynthesisOptions() const;
    QString FindFirstUsableLanguageCode(const Domain::CharacterLibraryEntry& Entry) const;
    const Domain::CharacterLibraryEntry* FindCurrentCharacterEntry() const;
    bool bHasCompleteTone(const Domain::ModelToneMetadata& Tone) const;
    bool bHasCompleteLanguage(const Domain::LanguageModelMetadata& Language) const;

    // === Dragging ===
    bool bCanStartDrag(const QPoint& Position) const;

    // === UI ===
    std::unique_ptr<Ui::FloatControlPanel> Ui;

    // === State ===
    bool                              bIsDragging       = false;
    bool                              bIsPlaying        = false;
    bool                              bAreLyricsShown   = true;
    bool                              bIsProgressSliderPressed = false;
    bool                              bUseDefaultPositionOnNextShow = true;
    bool                              bIsMuted          = false;
    bool                              bAlwaysOnTop      = true;
    bool                              bAllowNextProgressJump = false;
    int                               QueuedProgressSeekValue = 0;
    int                               LastDisplayedProgressValue = 0;
    int                               VolumeValue       = 100;
    int                               LoadingFrameIndex = 0;
    Domain::AppStatusSnapshot         CurrentAppStatus;
    std::vector<Domain::CharacterLibraryEntry> ModelEntries;
    QString                           PreferredCharacterId;
    QString                           PreferredLanguageCode;
    QString                           PreferredToneId;
    QPoint                            DragOffset;
    QTimer*                           LoadingTimer      = nullptr;
    QTimer*                           VolumeHideTimer   = nullptr;
    QFrame*                           VolumePopup       = nullptr;
    QSlider*                          VolumeSlider      = nullptr;
};
}
