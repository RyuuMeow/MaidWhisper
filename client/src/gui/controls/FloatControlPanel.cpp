#include "gui/controls/FloatControlPanel.h"

#include "gui/window/window_z_order.h"
#include "parser/text/segmentation_mode_registry.h"
#include "parser/text/text_language_scorer.h"
#include "ui_FloatControlPanel.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QCursor>
#include <QEvent>
#include <QFile>
#include <QFontMetrics>
#include <QFrame>
#include <QGuiApplication>
#include <QIcon>
#include <QListView>
#include <QMouseEvent>
#include <QDir>
#include <QResizeEvent>
#include <QScreen>
#include <QShowEvent>
#include <QSize>
#include <QSizePolicy>
#include <QSignalBlocker>
#include <QSlider>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>

namespace MaidWhisper::Gui
{
namespace
{
QString LanguageDisplayName(const QString& LanguageCode)
{
    if (LanguageCode == QStringLiteral("zh"))
    {
        return QCoreApplication::translate("FloatControlPanel", "Chinese");
    }

    if (LanguageCode == QStringLiteral("en"))
    {
        return QStringLiteral("English");
    }

    if (LanguageCode == QStringLiteral("ja"))
    {
        return QCoreApplication::translate("FloatControlPanel", "Japanese");
    }

    return LanguageCode;
}

double PlaybackRateFromText(QString SpeedText)
{
    if (SpeedText.endsWith(QLatin1Char('x')))
    {
        SpeedText.chop(1);
    }

    bool         bIsValidRate = false;
    const double PlaybackRate = SpeedText.toDouble(&bIsValidRate);
    return bIsValidRate && PlaybackRate > 0.0 ? PlaybackRate : 1.0;
}

QString NormalizeLanguageStrategy(const QString& Strategy)
{
    return Strategy == QStringLiteral("language-config-first")
        ? QStringLiteral("language-config-first")
        : QStringLiteral("none");
}

}

FloatControlPanel::FloatControlPanel(QWidget* Parent)
    : QWidget(Parent)
    , Ui(std::make_unique<Ui::FloatControlPanel>())
{
    Ui->setupUi(this);
    Ui->SurfaceFrame->setAttribute(Qt::WA_StyledBackground, true);

    ApplyWindowBehavior();
    LoadStyleSheet();
    SetupControls();
}

FloatControlPanel::~FloatControlPanel() = default;

void FloatControlPanel::SetPlaybackStatus(Domain::PlaybackStatus Status)
{
    bIsPlaying = Status == Domain::PlaybackStatus::Playing;
    UpdatePlayPauseButton();
}

void FloatControlPanel::SetProgress(qint64 PositionMs, qint64 DurationMs)
{
    constexpr int SliderMaximum = 1000;

    const qint64 SafeDurationMs = DurationMs > 0 ? DurationMs : 1;
    int          SliderValue    = static_cast<int>((PositionMs * SliderMaximum) / SafeDurationMs);
    if (SliderValue < 0)
    {
        SliderValue = 0;
    }
    else if (SliderValue > SliderMaximum)
    {
        SliderValue = SliderMaximum;
    }

    const QSignalBlocker Blocker(Ui->ProgressSlider);
    Ui->ProgressSlider->setMaximum(SliderMaximum);
    if (bIsProgressSliderPressed)
    {
        return;
    }

    if (!bAllowNextProgressJump && SliderValue < LastDisplayedProgressValue)
    {
        SliderValue = LastDisplayedProgressValue;
    }

    bAllowNextProgressJump = false;
    LastDisplayedProgressValue = SliderValue;
    Ui->ProgressSlider->setValue(SliderValue);
}

void FloatControlPanel::ResetProgress(qint64 PositionMs, qint64 DurationMs)
{
    bAllowNextProgressJump = true;
    SetProgress(PositionMs, DurationMs);
}

void FloatControlPanel::AllowNextProgressJump()
{
    bAllowNextProgressJump = true;
}

void FloatControlPanel::SetLyricsVisible(bool bIsVisible)
{
    bAreLyricsShown = bIsVisible;
    Ui->LyricsButton->setChecked(bAreLyricsShown);
}

void FloatControlPanel::SetModelLibraryEntries(const std::vector<Domain::CharacterLibraryEntry>& Entries)
{
    ModelEntries = Entries;
    PopulateCharacterOptions();
    PopulateLanguageOptions();
    PreferredLanguageCode = Ui->LanguageComboBox->currentData().toString();
    SelectPreferredLanguageForCurrentCharacter();
    PopulateToneOptions();
    EmitCurrentCharacterSelection();
    EmitCurrentLanguageSelection();
    EmitCurrentToneSelection();
    EmitCurrentSynthesisOptions();
}

void FloatControlPanel::SetAppStatus(const Domain::AppStatusSnapshot& Snapshot)
{
    CurrentAppStatus = Snapshot;
    UpdateStatusIndicator();
}

void FloatControlPanel::RestorePanelState(const Domain::PanelStateSettings& State)
{
    PreferredCharacterId  = State.CharacterId.trimmed();
    PreferredLanguageCode = State.LanguageCode.trimmed();
    PreferredToneId       = State.ToneId.trimmed();

    const QString PreferredSplitMode = State.SplitMode.trimmed();
    const int SplitModeIndex = Ui->SplitModeComboBox->findData(PreferredSplitMode);
    if (SplitModeIndex >= 0)
    {
        const QSignalBlocker Blocker(Ui->SplitModeComboBox);
        Ui->SplitModeComboBox->setCurrentIndex(SplitModeIndex);
    }

    const double SafePlaybackRate = std::clamp(State.PlaybackRate, 0.25, 4.0);
    const int PlaybackRateIndex = Ui->SpeedComboBox->findText(
        QStringLiteral("%1x").arg(SafePlaybackRate, 0, 'f', 2));
    if (PlaybackRateIndex >= 0)
    {
        const QSignalBlocker Blocker(Ui->SpeedComboBox);
        Ui->SpeedComboBox->setCurrentIndex(PlaybackRateIndex);
    }

    VolumeValue = std::clamp(static_cast<int>(std::lround(State.Volume * 100.0)), 0, 100);
    bIsMuted    = State.bMuted;
    if (VolumeSlider != nullptr)
    {
        const QSignalBlocker Blocker(VolumeSlider);
        VolumeSlider->setValue(VolumeValue);
    }
    UpdateVolumeButton();
}

Domain::PanelStateSettings FloatControlPanel::GetPanelState() const
{
    Domain::PanelStateSettings State;
    State.CharacterId  = Ui->CharacterComboBox->currentData().toString();
    State.LanguageCode = Ui->LanguageComboBox->currentData().toString();
    State.ToneId       = Ui->ToneComboBox->currentData().toString();
    State.SplitMode    = Ui->SplitModeComboBox->currentData().toString();
    State.PlaybackRate = PlaybackRateFromText(Ui->SpeedComboBox->currentText());
    State.Volume       = static_cast<double>(VolumeValue) / 100.0;
    State.bMuted       = bIsMuted;
    return State;
}

void FloatControlPanel::SetAlwaysOnTop(bool bShouldStayOnTop)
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

void FloatControlPanel::BringToFront()
{
    WindowZOrder::RaiseWithoutActivating(*this);
}

void FloatControlPanel::BringToFrontAndActivate()
{
    WindowZOrder::RaiseAndActivate(*this);
}

QString FloatControlPanel::GetCurrentCharacterId() const
{
    return Ui->CharacterComboBox->currentData().toString();
}

QString FloatControlPanel::GetCurrentCharacterPersonality() const
{
    const Domain::CharacterLibraryEntry* Entry = FindCurrentCharacterEntry();
    return Entry != nullptr ? Entry->Metadata.Personality : QString();
}

QString FloatControlPanel::GetCurrentLanguageCode() const
{
    return Ui->LanguageComboBox->currentData().toString();
}

Domain::TtsSynthesisOptions FloatControlPanel::GetCurrentSynthesisOptions() const
{
    return BuildCurrentSynthesisOptions();
}

Parser::SegmentationLevel FloatControlPanel::GetCurrentSegmentationLevel() const
{
    const QString ModeId = Ui->SplitModeComboBox->currentData().toString();
    const std::optional<Parser::SegmentationMode> Mode = Parser::SegmentationModeRegistry::FindById(ModeId);
    return Mode.has_value() ? Mode->Level : Parser::SegmentationModeRegistry::GetDefaultMode().Level;
}

bool FloatControlPanel::bCurrentCharacterHasCompleteLanguage(const QString& LanguageCode) const
{
    const Domain::CharacterLibraryEntry* Entry = FindCurrentCharacterEntry();
    if (Entry == nullptr)
    {
        return false;
    }

    return bHasCompleteLanguage(Entry->Metadata.Languages.value(LanguageCode));
}

QString FloatControlPanel::ApplyTextLanguageHint(const QString& Text, const QString& LanguageStrategy)
{
    const Parser::TextLanguageDetectionResult Result = Parser::TextLanguageScorer::ScoreText(Text);
    PreferredLanguageCode = Result.PrimaryLanguageCode;

    if (NormalizeLanguageStrategy(LanguageStrategy) == QStringLiteral("language-config-first"))
    {
        const Domain::CharacterLibraryEntry* Entry = FindCurrentCharacterEntry();
        const Domain::LanguageModelMetadata Language = Entry != nullptr
            ? Entry->Metadata.Languages.value(PreferredLanguageCode)
            : Domain::LanguageModelMetadata {};
        const int TargetIndex = Ui->LanguageComboBox->findData(PreferredLanguageCode);
        if (bHasCompleteLanguage(Language) && TargetIndex >= 0 && TargetIndex != Ui->LanguageComboBox->currentIndex())
        {
            const QSignalBlocker Blocker(Ui->LanguageComboBox);
            Ui->LanguageComboBox->setCurrentIndex(TargetIndex);
            PopulateToneOptions();
            EmitCurrentLanguageSelection();
            EmitCurrentToneSelection();
            EmitCurrentSynthesisOptions();
        }
    }

    return PreferredLanguageCode;
}

void FloatControlPanel::ShowNearPoint(const QPoint& GlobalPosition)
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

void FloatControlPanel::closeEvent(QCloseEvent* Event)
{
    QWidget::closeEvent(Event);
    emit PanelClosed();
}

void FloatControlPanel::mouseMoveEvent(QMouseEvent* Event)
{
    if (bIsDragging && (Event->buttons() & Qt::LeftButton))
    {
        move(Event->globalPosition().toPoint() - DragOffset);
        Event->accept();
        return;
    }

    QWidget::mouseMoveEvent(Event);
}

void FloatControlPanel::mousePressEvent(QMouseEvent* Event)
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

void FloatControlPanel::mouseReleaseEvent(QMouseEvent* Event)
{
    if (Event->button() == Qt::LeftButton)
    {
        bIsDragging = false;
    }

    QWidget::mouseReleaseEvent(Event);
}

void FloatControlPanel::resizeEvent(QResizeEvent* Event)
{
    QWidget::resizeEvent(Event);
    UpdateStatusIndicator();
}

void FloatControlPanel::showEvent(QShowEvent* Event)
{
    QWidget::showEvent(Event);
    if (bUseDefaultPositionOnNextShow)
    {
        MoveToDefaultPosition();
    }
}

bool FloatControlPanel::eventFilter(QObject* Watched, QEvent* Event)
{
    if (Watched == Ui->VolumeButton || Watched == VolumePopup)
    {
        if (Event->type() == QEvent::Enter)
        {
            ShowVolumePopup();
            return false;
        }

        if (Event->type() == QEvent::Leave)
        {
            HideVolumePopupSoon();
            return false;
        }
    }

    return QWidget::eventFilter(Watched, Event);
}

void FloatControlPanel::ApplyWindowBehavior()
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

void FloatControlPanel::LoadStyleSheet()
{
    QFile StyleFile(QStringLiteral(":/styles/FloatControlPanel.qss"));
    if (StyleFile.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        setStyleSheet(QString::fromUtf8(StyleFile.readAll()));
    }
}

void FloatControlPanel::SetupControls()
{
    const QSize ControlIconSize(18, 18);

    Ui->RewindButton->setIcon(QIcon(QStringLiteral(":/icons/rewind.svg")));
    Ui->PlayPauseButton->setIcon(QIcon(QStringLiteral(":/icons/play.svg")));
    Ui->ForwardButton->setIcon(QIcon(QStringLiteral(":/icons/fast-forward.svg")));
    Ui->VolumeButton->setIcon(QIcon(QStringLiteral(":/icons/volume.svg")));
    Ui->LyricsButton->setIcon(QIcon(QStringLiteral(":/icons/lyrics.svg")));
    Ui->ClipboardImportButton->setIcon(QIcon(QStringLiteral(":/icons/clipboard.svg")));
    Ui->SettingsButton->setIcon(QIcon(QStringLiteral(":/icons/settings.svg")));
    Ui->StatusRetryButton->setIcon(QIcon(QStringLiteral(":/icons/refresh.svg")));
    Ui->CloseButton->setIcon(QIcon(QStringLiteral(":/icons/close.svg")));

    Ui->RewindButton->setIconSize(ControlIconSize);
    Ui->PlayPauseButton->setIconSize(ControlIconSize);
    Ui->ForwardButton->setIconSize(ControlIconSize);
    Ui->VolumeButton->setIconSize(ControlIconSize);
    Ui->LyricsButton->setIconSize(ControlIconSize);
    Ui->ClipboardImportButton->setIconSize(ControlIconSize);
    Ui->SettingsButton->setIconSize(ControlIconSize);
    Ui->StatusRetryButton->setIconSize(QSize(15, 15));
    Ui->CloseButton->setIconSize(ControlIconSize);

    Ui->SpeedComboBox->setView(new QListView(Ui->SpeedComboBox));
    Ui->SplitModeComboBox->setView(new QListView(Ui->SplitModeComboBox));
    Ui->CharacterComboBox->setView(new QListView(Ui->CharacterComboBox));
    Ui->ToneComboBox->setView(new QListView(Ui->ToneComboBox));
    Ui->LanguageComboBox->setView(new QListView(Ui->LanguageComboBox));

    Ui->SpeedComboBox->setMaxVisibleItems(6);
    Ui->SplitModeComboBox->setMaxVisibleItems(6);
    Ui->CharacterComboBox->setMaxVisibleItems(6);
    Ui->ToneComboBox->setMaxVisibleItems(6);
    Ui->LanguageComboBox->setMaxVisibleItems(6);

    Ui->LyricsButton->setCheckable(true);
    Ui->LyricsButton->setChecked(bAreLyricsShown);
    Ui->SpeedComboBox->setCurrentText(QStringLiteral("1.00x"));
    SetupVolumeControls();
    PopulateSplitModeOptions();
    Ui->CharacterComboBox->clear();
    Ui->LanguageComboBox->clear();
    Ui->ToneComboBox->clear();
    CurrentAppStatus.Message = QStringLiteral("Ready");
    CurrentAppStatus.Level   = Domain::AppStatusLevel::Ready;
    CurrentAppStatus.Scope   = Domain::AppStatusScope::System;
    Ui->StatusIndicatorLabel->setText(QStringLiteral("●"));
    Ui->StatusTextLabel->setText(CurrentAppStatus.Message);
    Ui->StatusTextLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    Ui->StatusRetryButton->setText(QString());
    Ui->StatusRetryButton->setEnabled(false);
    Ui->StatusRetryButton->setProperty("retryAvailable", false);
    Ui->StatusRetryButton->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    ResetProgress();
    UpdatePlayPauseButton();

    LoadingTimer = new QTimer(this);
    LoadingTimer->setInterval(160);
    connect(LoadingTimer, &QTimer::timeout, this, [this]()
    {
        ++LoadingFrameIndex;
        UpdateStatusIndicator();
    });
    UpdateStatusIndicator();

    connect(Ui->RewindButton, &QToolButton::clicked, this, &FloatControlPanel::RewindRequested);
    connect(Ui->PlayPauseButton, &QToolButton::clicked, this, &FloatControlPanel::PlayPauseRequested);
    connect(Ui->ForwardButton, &QToolButton::clicked, this, &FloatControlPanel::ForwardRequested);
    connect(Ui->VolumeButton, &QToolButton::clicked, this, [this]()
    {
        SetMutedState(!bIsMuted);
    });
    connect(Ui->LyricsButton, &QToolButton::clicked, this, &FloatControlPanel::LyricsToggled);
    connect(Ui->ClipboardImportButton, &QToolButton::clicked, this, &FloatControlPanel::ClipboardImportRequested);
    connect(Ui->SettingsButton, &QToolButton::clicked, this, &FloatControlPanel::SettingsRequested);
    connect(Ui->StatusRetryButton, &QToolButton::clicked, this, [this]()
    {
        switch (CurrentAppStatus.Action)
        {
        case Domain::AppStatusAction::ContinueReading:
            emit ContinueReadingRequested();
            return;
        case Domain::AppStatusAction::RetryCurrentSegment:
            emit RetryCurrentSegmentRequested();
            return;
        case Domain::AppStatusAction::RetryBackend:
            emit RetryBackendRequested();
            return;
        case Domain::AppStatusAction::ApplyPendingSelection:
            emit ApplyPendingSelectionRequested();
            return;
        case Domain::AppStatusAction::None:
            return;
        }
    });
    connect(Ui->CloseButton, &QToolButton::clicked, this, &QWidget::close);
    connect(Ui->SpeedComboBox, &QComboBox::currentTextChanged, this, [this]()
    {
        EmitSelectedPlaybackRate();
        EmitCurrentSynthesisOptions();
    });
    connect(Ui->SplitModeComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int /*Index*/)
    {
        EmitCurrentSplitMode();
    });
    connect(Ui->CharacterComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int /*Index*/)
    {
        PreferredCharacterId = Ui->CharacterComboBox->currentData().toString();
        PopulateLanguageOptions();
        SelectPreferredLanguageForCurrentCharacter();
        PopulateToneOptions();
        EmitCurrentCharacterSelection();
        EmitCurrentLanguageSelection();
        EmitCurrentToneSelection();
        emit SynthesisSelectionChangeRequested(
            Domain::ReadingSelectionChange::Character,
            BuildCurrentSynthesisOptions());
    });
    connect(Ui->LanguageComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int /*Index*/)
    {
        PreferredLanguageCode = Ui->LanguageComboBox->currentData().toString();
        PopulateToneOptions();
        EmitCurrentLanguageSelection();
        EmitCurrentToneSelection();
        emit SynthesisSelectionChangeRequested(
            Domain::ReadingSelectionChange::Language,
            BuildCurrentSynthesisOptions());
    });
    connect(Ui->ToneComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int /*Index*/)
    {
        PreferredToneId = Ui->ToneComboBox->currentData().toString();
        EmitCurrentToneSelection();
        emit SynthesisSelectionChangeRequested(
            Domain::ReadingSelectionChange::Tone,
            BuildCurrentSynthesisOptions());
    });
    connect(Ui->ProgressSlider, &QSlider::sliderPressed, this, &FloatControlPanel::BeginProgressSeek);
    connect(Ui->ProgressSlider, &QSlider::sliderMoved, this, &FloatControlPanel::QueueProgressSeek);
    connect(Ui->ProgressSlider, &QSlider::sliderReleased, this, &FloatControlPanel::FinishProgressSeek);
}

void FloatControlPanel::MoveToDefaultPosition()
{
    const QScreen* Screen = QGuiApplication::primaryScreen();
    if (Screen == nullptr)
    {
        return;
    }

    const QRect AvailableGeometry = Screen->availableGeometry();
    const int   Margin            = 24;
    const int   TargetX           = AvailableGeometry.right() - width() - Margin;
    const int   TargetY           = AvailableGeometry.top() + Margin;

    move(TargetX, TargetY);
}

void FloatControlPanel::UpdatePlayPauseButton()
{
    if (bIsPlaying)
    {
        Ui->PlayPauseButton->setIcon(QIcon(QStringLiteral(":/icons/pause.svg")));
        Ui->PlayPauseButton->setToolTip(tr("Pause"));
        Ui->PlayPauseButton->setText(tr("Pause"));
        return;
    }

    Ui->PlayPauseButton->setIcon(QIcon(QStringLiteral(":/icons/play.svg")));
    Ui->PlayPauseButton->setToolTip(tr("Play"));
    Ui->PlayPauseButton->setText(tr("Play"));
}

void FloatControlPanel::PopulateCharacterOptions()
{
    const QSignalBlocker Blocker(Ui->CharacterComboBox);
    const QString CurrentCharacterId = Ui->CharacterComboBox->currentData().toString();
    const QString TargetCharacterId = !CurrentCharacterId.trimmed().isEmpty()
        ? CurrentCharacterId
        : PreferredCharacterId;
    Ui->CharacterComboBox->clear();

    for (const Domain::CharacterLibraryEntry& Entry : ModelEntries)
    {
        if (FindFirstUsableLanguageCode(Entry).trimmed().isEmpty())
        {
            continue;
        }

        const QString DisplayName = Entry.DisplayName.trimmed().isEmpty() ? Entry.CharacterId : Entry.DisplayName;
        Ui->CharacterComboBox->addItem(tr("Character: %1").arg(DisplayName), Entry.CharacterId);
    }

    const int TargetIndex = Ui->CharacterComboBox->findData(TargetCharacterId);
    if (TargetIndex >= 0)
    {
        Ui->CharacterComboBox->setCurrentIndex(TargetIndex);
    }

    if (Ui->CharacterComboBox->count() <= 0)
    {
        Ui->CharacterComboBox->addItem(tr("Character: Not configured"), QString());
    }
}

void FloatControlPanel::PopulateSplitModeOptions()
{
    const QSignalBlocker Blocker(Ui->SplitModeComboBox);
    Ui->SplitModeComboBox->clear();

    const std::vector<Parser::SegmentationMode>& Modes = Parser::SegmentationModeRegistry::GetAvailableModes();
    for (const Parser::SegmentationMode& Mode : Modes)
    {
        Ui->SplitModeComboBox->addItem(Mode.DisplayName, Mode.Id);
        Ui->SplitModeComboBox->setItemData(Ui->SplitModeComboBox->count() - 1, Mode.Description, Qt::ToolTipRole);
    }

    const Parser::SegmentationMode DefaultMode = Parser::SegmentationModeRegistry::GetDefaultMode();
    const int DefaultIndex = Ui->SplitModeComboBox->findData(DefaultMode.Id);
    if (DefaultIndex >= 0)
    {
        Ui->SplitModeComboBox->setCurrentIndex(DefaultIndex);
    }
}

void FloatControlPanel::PopulateLanguageOptions()
{
    const QSignalBlocker Blocker(Ui->LanguageComboBox);
    const QString CurrentLanguageCode = Ui->LanguageComboBox->currentData().toString();
    const QString TargetLanguageCode = !CurrentLanguageCode.trimmed().isEmpty()
        ? CurrentLanguageCode
        : PreferredLanguageCode;
    Ui->LanguageComboBox->clear();

    const Domain::CharacterLibraryEntry* Entry = FindCurrentCharacterEntry();
    if (Entry != nullptr)
    {
        for (const QString& LanguageCode : Entry->Metadata.Languages.keys())
        {
            const Domain::LanguageModelMetadata Language = Entry->Metadata.Languages.value(LanguageCode);
            if (!bHasCompleteLanguage(Language))
            {
                continue;
            }

            Ui->LanguageComboBox->addItem(tr("Language: %1").arg(LanguageDisplayName(LanguageCode)), LanguageCode);
        }
    }

    if (Ui->LanguageComboBox->count() <= 0)
    {
        Ui->LanguageComboBox->addItem(tr("Language: Chinese"), QStringLiteral("zh"));
    }

    const int TargetIndex = Ui->LanguageComboBox->findData(TargetLanguageCode);
    if (TargetIndex >= 0)
    {
        Ui->LanguageComboBox->setCurrentIndex(TargetIndex);
    }
}

void FloatControlPanel::PopulateToneOptions()
{
    const QSignalBlocker Blocker(Ui->ToneComboBox);
    const QString CurrentToneId = Ui->ToneComboBox->currentData().toString();
    Ui->ToneComboBox->clear();

    const QString CharacterId = Ui->CharacterComboBox->currentData().toString();
    const QString LanguageCode = Ui->LanguageComboBox->currentData().toString();

    for (const Domain::CharacterLibraryEntry& Entry : ModelEntries)
    {
        if (Entry.CharacterId != CharacterId)
        {
            continue;
        }

        const Domain::LanguageModelMetadata Language = Entry.Metadata.Languages.value(LanguageCode);
        for (const Domain::ModelToneMetadata& Tone : Language.Tones)
        {
            if (!bHasCompleteTone(Tone))
            {
                continue;
            }

            const QString DisplayName = Tone.DisplayName.trimmed().isEmpty() ? Tone.ToneId : Tone.DisplayName;
            Ui->ToneComboBox->addItem(tr("Tone: %1").arg(DisplayName), Tone.ToneId);
        }
        break;
    }

    if (Ui->ToneComboBox->count() <= 0)
    {
        Ui->ToneComboBox->addItem(tr("Tone: Not configured"), QString());
    }

    const QString TargetToneId = CurrentToneId.trimmed().isEmpty()
        ? PreferredToneId
        : CurrentToneId;
    const int TargetIndex = Ui->ToneComboBox->findData(TargetToneId);
    if (TargetIndex >= 0)
    {
        Ui->ToneComboBox->setCurrentIndex(TargetIndex);
    }
}

void FloatControlPanel::SelectPreferredLanguageForCurrentCharacter()
{
    const QSignalBlocker Blocker(Ui->LanguageComboBox);

    const Domain::CharacterLibraryEntry* Entry = FindCurrentCharacterEntry();
    if (Entry == nullptr)
    {
        return;
    }

    int TargetIndex = -1;
    if (!PreferredLanguageCode.trimmed().isEmpty())
    {
        const Domain::LanguageModelMetadata Language = Entry->Metadata.Languages.value(PreferredLanguageCode);
        if (bHasCompleteLanguage(Language))
        {
            TargetIndex = Ui->LanguageComboBox->findData(PreferredLanguageCode);
        }
    }

    if (TargetIndex < 0)
    {
        const QString FallbackLanguageCode = FindFirstUsableLanguageCode(*Entry);
        TargetIndex = Ui->LanguageComboBox->findData(FallbackLanguageCode);
    }

    if (TargetIndex < 0 && Ui->LanguageComboBox->count() > 0)
    {
        TargetIndex = 0;
    }

    if (TargetIndex >= 0)
    {
        Ui->LanguageComboBox->setCurrentIndex(TargetIndex);
    }
}

void FloatControlPanel::UpdateStatusIndicator()
{
    QString LevelName = QStringLiteral("ready");
    QString Indicator = QStringLiteral("●");

    switch (CurrentAppStatus.Level)
    {
    case Domain::AppStatusLevel::Ready:
        LevelName = QStringLiteral("ready");
        Indicator = QStringLiteral("●");
        if (LoadingTimer != nullptr)
        {
            LoadingTimer->stop();
        }
        break;
    case Domain::AppStatusLevel::Warning:
        LevelName = QStringLiteral("warning");
        Indicator = QStringLiteral("●");
        if (LoadingTimer != nullptr)
        {
            LoadingTimer->stop();
        }
        break;
    case Domain::AppStatusLevel::Error:
        LevelName = QStringLiteral("error");
        Indicator = QStringLiteral("●");
        if (LoadingTimer != nullptr)
        {
            LoadingTimer->stop();
        }
        break;
    case Domain::AppStatusLevel::Loading:
    {
        LevelName = QStringLiteral("loading");
        static const QString LoadingFrames[] =
        {
            QStringLiteral("◐"),
            QStringLiteral("◓"),
            QStringLiteral("◑"),
            QStringLiteral("◒")
        };
        Indicator = LoadingFrames[LoadingFrameIndex % 4];
        if (LoadingTimer != nullptr && !LoadingTimer->isActive())
        {
            LoadingTimer->start();
        }
        break;
    }
    }

    Ui->StatusIndicatorLabel->setProperty("statusLevel", LevelName);
    Ui->StatusTextLabel->setProperty("statusLevel", LevelName);
    Ui->StatusIndicatorLabel->style()->unpolish(Ui->StatusIndicatorLabel);
    Ui->StatusIndicatorLabel->style()->polish(Ui->StatusIndicatorLabel);
    Ui->StatusTextLabel->style()->unpolish(Ui->StatusTextLabel);
    Ui->StatusTextLabel->style()->polish(Ui->StatusTextLabel);

    const QString Message = CurrentAppStatus.Message.trimmed().isEmpty()
        ? QStringLiteral("Ready")
        : CurrentAppStatus.Message.trimmed();
    const bool bCanContinueReading = CurrentAppStatus.Action == Domain::AppStatusAction::ContinueReading;
    const bool bCanApplyPendingSelection = CurrentAppStatus.Action == Domain::AppStatusAction::ApplyPendingSelection;
    const bool bCanRetryBackend = CurrentAppStatus.Action == Domain::AppStatusAction::RetryBackend;
    const bool bCanRetryCurrentSegment = CurrentAppStatus.Action == Domain::AppStatusAction::RetryCurrentSegment;
    const bool bHasStatusAction = CurrentAppStatus.Action != Domain::AppStatusAction::None;
    Ui->StatusRetryButton->setEnabled(bHasStatusAction);
    Ui->StatusRetryButton->setIcon(bCanContinueReading
        ? QIcon(QStringLiteral(":/icons/play.svg"))
        : (bHasStatusAction ? QIcon(QStringLiteral(":/icons/refresh.svg")) : QIcon()));
    Ui->StatusRetryButton->setText(QString());
    Ui->StatusRetryButton->setToolTip(bCanContinueReading
            ? tr("Continue reading")
        : (bCanRetryBackend
                ? tr("Retry backend")
        : (bCanRetryCurrentSegment
                    ? tr("Retry current segment")
                    : (bCanApplyPendingSelection ? tr("Apply options and reprocess") : QString()))));
    Ui->StatusRetryButton->setProperty("retryAvailable", bHasStatusAction);
    Ui->StatusRetryButton->setAttribute(Qt::WA_TransparentForMouseEvents, !bHasStatusAction);
    Ui->StatusRetryButton->style()->unpolish(Ui->StatusRetryButton);
    Ui->StatusRetryButton->style()->polish(Ui->StatusRetryButton);

    const int StatusTextWidth = Ui->StatusTextLabel->width() > 24 ? Ui->StatusTextLabel->width() : 360;
    const QString DisplayMessage = QFontMetrics(Ui->StatusTextLabel->font()).elidedText(
        Message,
        Qt::ElideRight,
        StatusTextWidth);
    Ui->StatusIndicatorLabel->setText(Indicator);
    Ui->StatusTextLabel->setText(DisplayMessage);
    Ui->StatusTextLabel->setToolTip(Message);
}

void FloatControlPanel::SetupVolumeControls()
{
    Ui->VolumeButton->installEventFilter(this);

    VolumePopup = new QFrame(this, Qt::ToolTip | Qt::FramelessWindowHint);
    VolumePopup->setObjectName(QStringLiteral("VolumePopup"));
    VolumePopup->setAttribute(Qt::WA_StyledBackground, true);
    VolumePopup->installEventFilter(this);

    auto* PopupLayout = new QVBoxLayout(VolumePopup);
    PopupLayout->setContentsMargins(10, 12, 10, 12);
    PopupLayout->setSpacing(0);

    VolumeSlider = new QSlider(Qt::Vertical, VolumePopup);
    VolumeSlider->setObjectName(QStringLiteral("VolumeSlider"));
    VolumeSlider->setRange(0, 100);
    VolumeSlider->setValue(VolumeValue);
    VolumeSlider->setFixedSize(28, 112);
    PopupLayout->addWidget(VolumeSlider);

    VolumeHideTimer = new QTimer(this);
    VolumeHideTimer->setSingleShot(true);
    VolumeHideTimer->setInterval(180);
    connect(VolumeHideTimer, &QTimer::timeout, this, &FloatControlPanel::HideVolumePopupIfIdle);
    connect(VolumeSlider, &QSlider::valueChanged, this, &FloatControlPanel::SetVolumeValue);

    UpdateVolumeButton();
}

void FloatControlPanel::ShowVolumePopup()
{
    if (VolumePopup == nullptr || VolumeSlider == nullptr)
    {
        return;
    }

    if (VolumeHideTimer != nullptr)
    {
        VolumeHideTimer->stop();
    }

    VolumeSlider->setValue(VolumeValue);
    const QPoint ButtonTopLeft = Ui->VolumeButton->mapToGlobal(QPoint(0, 0));
    const int PopupX = ButtonTopLeft.x() + (Ui->VolumeButton->width() - VolumePopup->sizeHint().width()) / 2;
    const int PopupY = ButtonTopLeft.y() - VolumePopup->sizeHint().height() - 8;
    VolumePopup->move(PopupX, PopupY);
    VolumePopup->show();
    VolumePopup->raise();
}

void FloatControlPanel::HideVolumePopupSoon()
{
    if (VolumeHideTimer != nullptr)
    {
        VolumeHideTimer->start();
    }
}

void FloatControlPanel::HideVolumePopupIfIdle()
{
    if (VolumePopup == nullptr || !VolumePopup->isVisible())
    {
        return;
    }

    const QPoint CursorPosition = QCursor::pos();
    const QRect ButtonRect(Ui->VolumeButton->mapToGlobal(QPoint(0, 0)), Ui->VolumeButton->size());
    const QRect PopupRect(VolumePopup->mapToGlobal(QPoint(0, 0)), VolumePopup->size());
    if (ButtonRect.contains(CursorPosition) || PopupRect.contains(CursorPosition))
    {
        HideVolumePopupSoon();
        return;
    }

    VolumePopup->hide();
}

void FloatControlPanel::SetMutedState(bool bNewMuted)
{
    bIsMuted = bNewMuted;
    UpdateVolumeButton();
    emit MutedChanged(bIsMuted);
}

void FloatControlPanel::SetVolumeValue(int NewVolumeValue)
{
    VolumeValue = std::clamp(NewVolumeValue, 0, 100);
    if (VolumeValue > 0 && bIsMuted)
    {
        bIsMuted = false;
        emit MutedChanged(false);
    }

    UpdateVolumeButton();
    emit VolumeChanged(static_cast<double>(VolumeValue) / 100.0);
}

void FloatControlPanel::UpdateVolumeButton()
{
    const bool bEffectiveMuted = bIsMuted || VolumeValue <= 0;
    Ui->VolumeButton->setIcon(QIcon(bEffectiveMuted
        ? QStringLiteral(":/icons/volume-muted.svg")
        : QStringLiteral(":/icons/volume.svg")));
    Ui->VolumeButton->setToolTip(bEffectiveMuted
        ? tr("Unmute")
        : tr("Volume"));
}

void FloatControlPanel::EmitSelectedPlaybackRate()
{
    emit PlaybackRateChanged(BuildCurrentSynthesisOptions().PlaybackRate);
}

void FloatControlPanel::EmitCurrentSplitMode()
{
    const QString ModeId = Ui->SplitModeComboBox->currentData().toString();
    const std::optional<Parser::SegmentationMode> Mode = Parser::SegmentationModeRegistry::FindById(ModeId);
    if (!Mode.has_value())
    {
        const Parser::SegmentationMode DefaultMode = Parser::SegmentationModeRegistry::GetDefaultMode();
        emit SplitModeChanged(DefaultMode.Level, DefaultMode.Id);
        return;
    }

    emit SplitModeChanged(Mode->Level, Mode->Id);
}

void FloatControlPanel::EmitProgressSeek(int SliderValue)
{
    const int SliderMaximum = Ui->ProgressSlider->maximum();
    if (SliderMaximum <= 0)
    {
        return;
    }

    const double Ratio = static_cast<double>(SliderValue) / static_cast<double>(SliderMaximum);
    emit ProgressSeekRequested(Ratio);
}

void FloatControlPanel::BeginProgressSeek()
{
    bIsProgressSliderPressed = true;
    QueuedProgressSeekValue  = Ui->ProgressSlider->value();
}

void FloatControlPanel::QueueProgressSeek(int SliderValue)
{
    bIsProgressSliderPressed = true;
    QueuedProgressSeekValue  = SliderValue;

    const int SliderMaximum = Ui->ProgressSlider->maximum();
    if (SliderMaximum <= 0)
    {
        return;
    }

    const double Ratio = static_cast<double>(SliderValue) / static_cast<double>(SliderMaximum);
    emit ProgressPreviewRequested(Ratio);
}

void FloatControlPanel::FinishProgressSeek()
{
    bIsProgressSliderPressed = false;
    QueuedProgressSeekValue  = Ui->ProgressSlider->value();
    LastDisplayedProgressValue = QueuedProgressSeekValue;
    AllowNextProgressJump();

    EmitProgressSeek(QueuedProgressSeekValue);
}

void FloatControlPanel::EmitCurrentCharacterSelection()
{
    emit CharacterSelectionChanged(Ui->CharacterComboBox->currentData().toString());
}

void FloatControlPanel::EmitCurrentLanguageSelection()
{
    emit LanguageSelectionChanged(Ui->LanguageComboBox->currentData().toString());
}

void FloatControlPanel::EmitCurrentToneSelection()
{
    emit ToneSelectionChanged(Ui->ToneComboBox->currentData().toString());
}

void FloatControlPanel::EmitCurrentSynthesisOptions()
{
    emit SynthesisOptionsChanged(BuildCurrentSynthesisOptions());
}

Domain::TtsSynthesisOptions FloatControlPanel::BuildCurrentSynthesisOptions() const
{
    Domain::TtsSynthesisOptions Options;
    Options.CharacterId   = Ui->CharacterComboBox->currentData().toString();
    Options.LanguageCode  = Ui->LanguageComboBox->currentData().toString();
    Options.ToneId        = Ui->ToneComboBox->currentData().toString();
    Options.PlaybackRate  = PlaybackRateFromText(Ui->SpeedComboBox->currentText());
    Options.SplitMode     = Ui->SplitModeComboBox->currentData().toString();
    if (Options.SplitMode.trimmed().isEmpty())
    {
        Options.SplitMode = Parser::SegmentationModeRegistry::GetDefaultMode().Id;
    }

    for (const Domain::CharacterLibraryEntry& Entry : ModelEntries)
    {
        if (Entry.CharacterId != Options.CharacterId)
        {
            continue;
        }

        Options.CharacterDisplayName = Entry.DisplayName;

        const Domain::LanguageModelMetadata Language = Entry.Metadata.Languages.value(Options.LanguageCode);
        const QDir                          LanguageDirectory(QDir(Entry.RootPath).filePath(Options.LanguageCode));
        Options.SynthesisRate = Language.SynthesisRate;
        Options.VoiceRate     = Language.VoiceRate;
        Options.Temperature   = Language.Temperature;
        if (!Language.PthModelFile.isEmpty())
        {
            Options.PthModelPath = LanguageDirectory.filePath(Language.PthModelFile);
        }

        if (!Language.CkptModelFile.isEmpty())
        {
            Options.CkptModelPath = LanguageDirectory.filePath(Language.CkptModelFile);
        }

        for (const Domain::ModelToneMetadata& Tone : Language.Tones)
        {
            if (Tone.ToneId != Options.ToneId)
            {
                continue;
            }

            Options.ToneDisplayName   = Tone.DisplayName;
            Options.ReferenceText     = Tone.SubtitleText;
            Options.ReferenceAudioPath = Tone.AudioFile.isEmpty() ? QString() : LanguageDirectory.filePath(Tone.AudioFile);
            break;
        }

        break;
    }

    return Options;
}

QString FloatControlPanel::FindFirstUsableLanguageCode(const Domain::CharacterLibraryEntry& Entry) const
{
    for (const QString& LanguageCode : Entry.Metadata.Languages.keys())
    {
        const Domain::LanguageModelMetadata Language = Entry.Metadata.Languages.value(LanguageCode);
        if (bHasCompleteLanguage(Language))
        {
            return LanguageCode;
        }
    }

    return QString();
}

const Domain::CharacterLibraryEntry* FloatControlPanel::FindCurrentCharacterEntry() const
{
    const QString CharacterId = Ui->CharacterComboBox->currentData().toString();
    for (const Domain::CharacterLibraryEntry& Entry : ModelEntries)
    {
        if (Entry.CharacterId == CharacterId)
        {
            return &Entry;
        }
    }

    return nullptr;
}

bool FloatControlPanel::bHasCompleteTone(const Domain::ModelToneMetadata& Tone) const
{
    return !Tone.AudioFile.trimmed().isEmpty() && !Tone.SubtitleText.trimmed().isEmpty();
}

bool FloatControlPanel::bHasCompleteLanguage(const Domain::LanguageModelMetadata& Language) const
{
    for (const Domain::ModelToneMetadata& Tone : Language.Tones)
    {
        if (bHasCompleteTone(Tone))
        {
            return true;
        }
    }

    return false;
}

bool FloatControlPanel::bCanStartDrag(const QPoint& Position) const
{
    constexpr int DragZoneHeight = 52;

    if (Position.y() > DragZoneHeight)
    {
        return false;
    }

    const QWidget* TargetWidget = childAt(Position);
    while (TargetWidget != nullptr)
    {
        if (qobject_cast<const QToolButton*>(TargetWidget) != nullptr || qobject_cast<const QComboBox*>(TargetWidget) != nullptr)
        {
            return false;
        }

        TargetWidget = TargetWidget->parentWidget();
    }

    return true;
}
}
