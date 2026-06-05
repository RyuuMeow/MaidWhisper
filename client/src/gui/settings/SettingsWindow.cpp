#include "gui/settings/SettingsWindow.h"

#include "core/config/build_config.h"
#include "gui/settings/AppLogListModel.h"
#include "gui/window/window_z_order.h"
#include "services/llm/llm_provider_repository.h"
#include "services/llm/persona_creativity_repository.h"
#include "services/llm/prompt_repository.h"
#include "ui_SettingsWindow.h"

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSlider>
#include <QAction>
#include <QButtonGroup>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QDesktopServices>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QFont>
#include <QFontMetrics>
#include <QFormLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QIcon>
#include <QItemSelectionModel>
#include <QIntValidator>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMimeData>
#include <QMouseEvent>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QScreen>
#include <QShowEvent>
#include <QSize>
#include <QSizePolicy>
#include <QSlider>
#include <QSpinBox>
#include <QStyle>
#include <QStringList>
#include <QTextEdit>
#include <QToolButton>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QScrollBar>
#include <QScrollArea>
#include <QWheelEvent>

#include <algorithm>

namespace MaidWhisper::Gui
{
namespace
{
constexpr int GeneralPageIndex = 0;
constexpr int SystemPageIndex  = 1;
constexpr int ModelsPageIndex  = 2;
constexpr int AboutPageIndex   = 3;
constexpr int LogPageIndex     = 4;
constexpr int LlmProviderEndpointUrlRole        = Qt::UserRole + 1;
constexpr int LlmProviderModelsRole             = Qt::UserRole + 2;
constexpr int LlmProviderDefaultModelRole       = Qt::UserRole + 3;
constexpr int LlmProviderModelsEndpointPathRole = Qt::UserRole + 4;

QString NormalizeDisplayName(const QString& Name, const QString& Fallback)
{
    const QString TrimmedName = Name.trimmed();
    return TrimmedName.isEmpty() ? Fallback : TrimmedName;
}

QString FormatByteSize(qint64 Bytes)
{
    double Value = static_cast<double>(std::max<qint64>(0, Bytes));
    const QStringList Units {
        QStringLiteral("B"),
        QStringLiteral("KB"),
        QStringLiteral("MB"),
        QStringLiteral("GB"),
    };
    int UnitIndex = 0;
    while (Value >= 1024.0 && UnitIndex < Units.size() - 1)
    {
        Value /= 1024.0;
        ++UnitIndex;
    }

    return UnitIndex == 0
        ? QStringLiteral("%1 %2").arg(static_cast<qint64>(Value)).arg(Units[UnitIndex])
        : QStringLiteral("%1 %2").arg(Value, 0, 'f', 1).arg(Units[UnitIndex]);
}

}

SettingsWindow::SettingsWindow(QWidget* Parent)
    : QWidget(Parent)
    , Ui(std::make_unique<Ui::SettingsWindow>())
{
    Ui->setupUi(this);
    Ui->SettingsSurfaceFrame->setAttribute(Qt::WA_StyledBackground, true);
    Ui->ShortcutSectionFrame->setAttribute(Qt::WA_StyledBackground, true);
    Ui->TtsSectionFrame->setAttribute(Qt::WA_StyledBackground, true);
    Ui->AppearanceSectionFrame->setAttribute(Qt::WA_StyledBackground, true);
    Ui->ModelDetailFrame->setAcceptDrops(true);
    Ui->ModelDetailFrame->installEventFilter(this);

    ApplyWindowBehavior();
    LoadStyleSheet();
    SetupControls();
    SetupNavigation();
}

SettingsWindow::~SettingsWindow() = default;

void SettingsWindow::SetSettingsData(const SettingsData& NewSettingsData)
{
    SetAlwaysOnTop(NewSettingsData.System.bAlwaysOnTop);
    Settings              = NewSettingsData;
    CurrentCharacterIndex = Settings.Characters.empty() ? -1 : 0;
    CurrentLanguage       = QStringLiteral("zh");
    PendingDeletedCharacterIds.clear();
    PendingDeletedFilePaths.clear();
    bIsClosingAccepted      = false;
    bCloseSavedDuringPrompt = false;

    const bool bWasPopulating = bIsPopulating;
    bIsPopulating = true;

    ReloadModelLibrary();
    PopulateAllFields();

    bIsPopulating        = bWasPopulating;
    BaselineSettings     = Settings;
    BaselineModelEntries = ModelEntries;
    bHasUnsavedChanges   = false;
    UpdateSaveButtonState();
}

void SettingsWindow::SetAlwaysOnTop(bool bShouldStayOnTop)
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

void SettingsWindow::BringToFront()
{
    WindowZOrder::RaiseAndActivate(*this);
}

SettingsData SettingsWindow::GetSettingsData() const
{
    SettingsData Result = Settings;
    CommitCurrentCharacterToData(Result);

    Result.General.Hotkey                        = Ui->HotkeyButton->text();
    Result.General.BackendApiUrl                 = Ui->BackendApiLineEdit->text();
    Result.General.TtsBackendMode                = Ui->TtsBackendModeComboBox->currentData().toString();
    Result.General.bAutoStartBackendServer       = Ui->AutoStartBackendServerCheckBox->isChecked();
    Result.General.bAutoStartGptSovits           = Ui->AutoStartGptSovitsCheckBox->isChecked();
    Result.General.GptSovitsApiUrl               = Ui->GptSovitsApiLineEdit->text();
    Result.General.GptSovitsLaunchScriptPath     = Ui->GptSovitsLaunchScriptLineEdit->text();
    Result.GptSovitsLifecycle.bReleaseWhenIdle   = Ui->ReleaseGptSovitsWhenIdleCheckBox->isChecked();
    bool bHasValidGptSovitsIdleTimeout = false;
    const int GptSovitsIdleTimeoutMinutes =
        Ui->GptSovitsIdleTimeoutMinutesComboBox->currentText().trimmed().toInt(&bHasValidGptSovitsIdleTimeout);
    Result.GptSovitsLifecycle.IdleTimeoutMinutes = std::clamp(
        bHasValidGptSovitsIdleTimeout ? GptSovitsIdleTimeoutMinutes : 10,
        1,
        1440);
    Result.Data.bClearCacheWhenFloatingPanelCloses =
        ClearCacheWhenPanelClosesCheckBox != nullptr && ClearCacheWhenPanelClosesCheckBox->isChecked();
    Result.General.bAutoShowLyricsOnReading      = Ui->AutoShowLyricsCheckBox->isChecked();
    Result.General.InterfaceLanguage             = Ui->InterfaceLanguageComboBox->currentData().toString();
    Result.General.BackgroundTriggerLanguageStrategy = BackgroundTriggerLanguageStrategyComboBox != nullptr
        ? BackgroundTriggerLanguageStrategyComboBox->currentData().toString()
        : QStringLiteral("language-config-first");
    Result.General.PanelTriggerLanguageStrategy = PanelTriggerLanguageStrategyComboBox != nullptr
        ? PanelTriggerLanguageStrategyComboBox->currentData().toString()
        : QStringLiteral("none");
    Result.InputBehavior.bAutoStartReadingAfterHotkeyCapture =
        Ui->AutoStartReadingAfterHotkeyCaptureCheckBox->isChecked();
    Result.Reading.MaxTtsRetryCount              = Ui->TtsRetryCountSpinBox->value();
    Result.Reading.InitialPreloadCount           = Ui->InitialPreloadCountSpinBox->value();
    Result.Reading.MidReadPrefetchCount          = Ui->MidReadPrefetchCountSpinBox->value();
    Result.Reading.bAutoSkipFailedSegments       = Ui->AutoSkipFailedSegmentCheckBox->isChecked();
    if (AiPersonaEnabledCheckBox != nullptr)
    {
        Result.AiOptimize.bEnabled            = AiPersonaEnabledCheckBox->isChecked();
        Result.AiOptimize.bPersonaEnabled     = AiPersonaEnabledCheckBox->isChecked();
        Result.AiOptimize.PersonaCreativityLevel = AiPersonaCreativitySlider != nullptr
            ? AiPersonaCreativitySlider->value()
            : 1;
        Result.AiOptimize.bTranslationEnabled = AiTranslationEnabledCheckBox != nullptr && AiTranslationEnabledCheckBox->isChecked();
        Result.AiOptimize.ChinesePreference   = AiChinesePreferenceComboBox != nullptr
            ? AiChinesePreferenceComboBox->currentData().toString()
            : QStringLiteral("traditional");
        Result.AiOptimize.Provider            = LlmProviderComboBox != nullptr ? LlmProviderComboBox->currentData().toString() : QStringLiteral("openai-compatible");
        Result.AiOptimize.EndpointUrl         = LlmEndpointLineEdit != nullptr ? LlmEndpointLineEdit->text() : QString();
        Result.AiOptimize.ModelName           = LlmModelComboBox != nullptr ? LlmModelComboBox->currentText() : QString();
        Result.AiOptimize.ApiKey              = LlmApiKeyLineEdit != nullptr ? LlmApiKeyLineEdit->text() : QString();
        Result.AiOptimize.SystemPromptId      = QStringLiteral("reading_text_optimize");
    }
    Result.System.bStartWithWindows              = Ui->StartWithWindowsCheckBox->isChecked();
    Result.System.bMinimizeToTrayOnClose         = Ui->MinimizeToTrayCheckBox->isChecked();
    Result.System.bAlwaysOnTop                   = Ui->AlwaysOnTopCheckBox->isChecked();
    return Result;
}

void SettingsWindow::SetLogEvents(const std::vector<Domain::AppLogEvent>& NewLogEvents)
{
    if (LogModel == nullptr)
    {
        return;
    }

    LogModel->SetEvents(NewLogEvents);
    bLogFollowTailEnabled = true;
    RequestLogScrollToBottomIfNeeded();
}

void SettingsWindow::AppendLogEvent(const Domain::AppLogEvent& Event)
{
    if (LogModel == nullptr)
    {
        return;
    }

    LogModel->AppendEvent(Event);
    RequestLogScrollToBottomIfNeeded();
}

void SettingsWindow::SetBackendHealthChecking(const QString& BackendApiUrl)
{
    if (BackendHealthStatusLabel == nullptr)
    {
        return;
    }

    const QString DisplayUrl = BackendApiUrl.trimmed();
    BackendHealthStatusLabel->setText(tr("Checking... %1").arg(DisplayUrl));
    ApplyBackendHealthStatusStyle(QStringLiteral("loading"));
    if (BackendHealthCheckButton != nullptr)
    {
        BackendHealthCheckButton->setEnabled(false);
    }
}

void SettingsWindow::SetAudioCacheInfo(const QString& CachePath, qint64 CacheSizeBytes)
{
    if (AudioCachePathValueLabel != nullptr)
    {
        AudioCachePathValueLabel->setText(CachePath);
        AudioCachePathValueLabel->setToolTip(CachePath);
    }
    if (AudioCacheSizeValueLabel != nullptr)
    {
        AudioCacheSizeValueLabel->setText(FormatByteSize(CacheSizeBytes));
    }
}

void SettingsWindow::SetAudioCacheStatus(const QString& Message, const QString& State)
{
    if (AudioCacheStatusLabel == nullptr)
    {
        return;
    }

    AudioCacheStatusLabel->setText(Message);
    AudioCacheStatusLabel->setProperty("statusLevel", State);
    AudioCacheStatusLabel->style()->unpolish(AudioCacheStatusLabel);
    AudioCacheStatusLabel->style()->polish(AudioCacheStatusLabel);
    AudioCacheStatusLabel->update();
}

void SettingsWindow::SetBackendHealthStatus(const Domain::BackendHealthResult& Result)
{
    if (BackendHealthStatusLabel == nullptr)
    {
        return;
    }

    const QString Message = Result.Message.trimmed();
    switch (Result.Status)
    {
    case Domain::BackendAvailability::Available:
        BackendHealthStatusLabel->setText(Message.isEmpty()
            ? tr("Backend available")
            : tr("Backend available: %1").arg(Message));
        ApplyBackendHealthStatusStyle(QStringLiteral("ready"));
        break;
    case Domain::BackendAvailability::Unavailable:
        BackendHealthStatusLabel->setText(Message.isEmpty()
            ? tr("Backend unavailable")
            : tr("Backend unavailable: %1").arg(Message));
        ApplyBackendHealthStatusStyle(QStringLiteral("error"));
        break;
    case Domain::BackendAvailability::Checking:
        SetBackendHealthChecking(Result.BackendApiUrl);
        return;
    case Domain::BackendAvailability::Unknown:
    default:
        BackendHealthStatusLabel->setText(tr("Not checked yet"));
        ApplyBackendHealthStatusStyle(QStringLiteral("unknown"));
        break;
    }

    UpdateBackendHealthControls();
}

void SettingsWindow::ShowNearPoint(const QPoint& GlobalPosition)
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

bool SettingsWindow::eventFilter(QObject* WatchedObject, QEvent* Event)
{
    if (WatchedObject == Ui->HotkeyButton && bIsRecordingHotkey)
    {
        if (Event->type() == QEvent::KeyRelease)
        {
            QKeyEvent* KeyEvent = static_cast<QKeyEvent*>(Event);
            switch (KeyEvent->key())
            {
            case Qt::Key_Control:
                HotkeyRecordingModifiers &= ~Qt::KeyboardModifiers(Qt::ControlModifier);
                break;
            case Qt::Key_Shift:
                HotkeyRecordingModifiers &= ~Qt::KeyboardModifiers(Qt::ShiftModifier);
                break;
            case Qt::Key_Alt:
                HotkeyRecordingModifiers &= ~Qt::KeyboardModifiers(Qt::AltModifier);
                break;
            case Qt::Key_Meta:
                HotkeyRecordingModifiers &= ~Qt::KeyboardModifiers(Qt::MetaModifier);
                break;
            default:
                break;
            }

            KeyEvent->accept();
            return true;
        }

        if (Event->type() == QEvent::KeyPress)
        {
            QKeyEvent* KeyEvent = static_cast<QKeyEvent*>(Event);
            if (KeyEvent->key() == Qt::Key_Escape)
            {
                CancelHotkeyRecording();
                KeyEvent->accept();
                return true;
            }

            switch (KeyEvent->key())
            {
            case Qt::Key_Control:
                HotkeyRecordingModifiers |= Qt::ControlModifier;
                KeyEvent->accept();
                return true;
            case Qt::Key_Shift:
                HotkeyRecordingModifiers |= Qt::ShiftModifier;
                KeyEvent->accept();
                return true;
            case Qt::Key_Alt:
                HotkeyRecordingModifiers |= Qt::AltModifier;
                KeyEvent->accept();
                return true;
            case Qt::Key_Meta:
                HotkeyRecordingModifiers |= Qt::MetaModifier;
                KeyEvent->accept();
                return true;
            default:
                break;
            }

            const QString HotkeyText = BuildHotkeyTextFromKeyEvent(KeyEvent);
            if (!HotkeyText.isEmpty())
            {
                FinishHotkeyRecording(HotkeyText);
            }
            else
            {
                Ui->HotkeyButton->setText(tr("Press Ctrl/Shift/Alt/Win + A-Z/0-9/F1-F24"));
            }

            KeyEvent->accept();
            return true;
        }

        if (Event->type() == QEvent::FocusOut)
        {
            CancelHotkeyRecording();
        }
    }

    if (Ui != nullptr && Ui->LogConsoleListView != nullptr && WatchedObject == Ui->LogConsoleListView->viewport())
    {
        if (Event->type() == QEvent::Wheel)
        {
            QWheelEvent* WheelEvent = static_cast<QWheelEvent*>(Event);
            if ((WheelEvent->modifiers() & Qt::ShiftModifier) != 0)
            {
                QScrollBar* HorizontalScrollBar = Ui->LogConsoleListView->horizontalScrollBar();
                if (HorizontalScrollBar != nullptr)
                {
                    int Delta = WheelEvent->pixelDelta().x();
                    if (Delta == 0)
                    {
                        Delta = WheelEvent->pixelDelta().y();
                    }
                    if (Delta == 0)
                    {
                        Delta = WheelEvent->angleDelta().x();
                    }
                    if (Delta == 0)
                    {
                        Delta = WheelEvent->angleDelta().y();
                    }

                    HorizontalScrollBar->setValue(HorizontalScrollBar->value() - Delta);
                    WheelEvent->accept();
                    return true;
                }
            }

            CancelLogStickyScroll();
        }
    }

    QWidget* DropTargetWidget = GetDropTargetWidget(WatchedObject);
    if (DropTargetWidget != nullptr)
    {
        if (Event->type() == QEvent::DragEnter || Event->type() == QEvent::DragMove)
        {
            QDragMoveEvent* DragEvent = static_cast<QDragMoveEvent*>(Event);
            const QString FilePath = ExtractFirstLocalFilePath(DragEvent->mimeData()->urls());
            const bool bCanAccept = bCanAcceptDroppedFile(DropTargetWidget, FilePath);
            SetDropHoverState(DropTargetWidget, bCanAccept);

            if (bCanAccept)
            {
                DragEvent->acceptProposedAction();
                return true;
            }

            DragEvent->ignore();
            return true;
        }

        if (Event->type() == QEvent::DragLeave)
        {
            SetDropHoverState(DropTargetWidget, false);
            return true;
        }

        if (Event->type() == QEvent::Drop)
        {
            QDropEvent* DropEvent = static_cast<QDropEvent*>(Event);
            const QString FilePath = ExtractFirstLocalFilePath(DropEvent->mimeData()->urls());
            SetDropHoverState(DropTargetWidget, false);

            if (bCanAcceptDroppedFile(DropTargetWidget, FilePath))
            {
                ApplyDroppedFilePathToTarget(DropTargetWidget, FilePath);
                DropEvent->acceptProposedAction();
                return true;
            }

            DropEvent->ignore();
            return true;
        }
    }

    if (WatchedObject == Ui->ModelDetailFrame)
    {
        if (Event->type() == QEvent::DragEnter)
        {
            QDragEnterEvent* DragEvent = static_cast<QDragEnterEvent*>(Event);
            if (DragEvent->mimeData()->hasUrls())
            {
                DragEvent->acceptProposedAction();
                return true;
            }
        }

        if (Event->type() == QEvent::Drop)
        {
            QDropEvent* DropEvent = static_cast<QDropEvent*>(Event);
            ClearDropHoverState();
            HandleDroppedFiles(DropEvent->mimeData()->urls());
            DropEvent->acceptProposedAction();
            return true;
        }
    }

    return QWidget::eventFilter(WatchedObject, Event);
}

void SettingsWindow::mouseMoveEvent(QMouseEvent* Event)
{
    if (bIsDragging && (Event->buttons() & Qt::LeftButton))
    {
        move(Event->globalPosition().toPoint() - DragOffset);
        Event->accept();
        return;
    }

    QWidget::mouseMoveEvent(Event);
}

void SettingsWindow::mousePressEvent(QMouseEvent* Event)
{
    if (Event->button() == Qt::LeftButton && bCanStartDrag(Event->position().toPoint()))
    {
        bIsDragging = true;
        DragOffset  = Event->globalPosition().toPoint() - frameGeometry().topLeft();
        Event->accept();
        return;
    }

    QWidget::mousePressEvent(Event);
}

void SettingsWindow::mouseReleaseEvent(QMouseEvent* Event)
{
    if (Event->button() == Qt::LeftButton)
    {
        bIsDragging = false;
    }

    QWidget::mouseReleaseEvent(Event);
}

void SettingsWindow::closeEvent(QCloseEvent* Event)
{
    if (bIsClosingAccepted || ConfirmCloseWithUnsavedChanges())
    {
        bIsClosingAccepted = false;
        Event->accept();
        return;
    }

    Event->ignore();
}

void SettingsWindow::showEvent(QShowEvent* Event)
{
    QWidget::showEvent(Event);
    if (bUseDefaultPositionOnNextShow)
    {
        MoveToDefaultPosition();
    }
}

void SettingsWindow::ApplyWindowBehavior()
{
    Qt::WindowFlags Flags = Qt::Tool | Qt::FramelessWindowHint;
    if (bAlwaysOnTop)
    {
        Flags |= Qt::WindowStaysOnTopHint;
    }

    setWindowFlags(Flags);
    setAttribute(Qt::WA_TranslucentBackground, true);
}

void SettingsWindow::LoadStyleSheet()
{
    QFile StyleFile(QStringLiteral(":/styles/SettingsWindow.qss"));
    if (StyleFile.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        setStyleSheet(QString::fromUtf8(StyleFile.readAll()));
    }
}

void SettingsWindow::SetupControls()
{
    const QSize SmallIconSize(16, 16);
    const QSize PathIconSize(22, 22);

    Ui->CloseButton->setIcon(QIcon(QStringLiteral(":/icons/close.svg")));
    Ui->CloseButton->setIconSize(SmallIconSize);
    Ui->AddCharacterButton->setIcon(QIcon(QStringLiteral(":/icons/plus.svg")));
    Ui->AddCharacterButton->setIconSize(SmallIconSize);
    Ui->RemoveCharacterButton->setIcon(QIcon(QStringLiteral(":/icons/close.svg")));
    Ui->RemoveCharacterButton->setIconSize(SmallIconSize);
    Ui->RefreshCharacterButton->setIcon(QIcon(QStringLiteral(":/icons/refresh.svg")));
    Ui->RefreshCharacterButton->setIconSize(SmallIconSize);
    Ui->AddVoiceButton->setIcon(QIcon(QStringLiteral(":/icons/plus.svg")));
    Ui->AddVoiceButton->setIconSize(SmallIconSize);
    Ui->BrowsePthModelButton->setIcon(QIcon(QStringLiteral(":/icons/folder.svg")));
    Ui->BrowsePthModelButton->setIconSize(PathIconSize);
    Ui->BrowseCkptModelButton->setIcon(QIcon(QStringLiteral(":/icons/folder.svg")));
    Ui->BrowseCkptModelButton->setIconSize(PathIconSize);
    Ui->BrowseGptSovitsLaunchScriptButton->setIcon(QIcon(QStringLiteral(":/icons/folder.svg")));
    Ui->BrowseGptSovitsLaunchScriptButton->setIconSize(PathIconSize);
    Ui->SaveButton->setIcon(QIcon(QStringLiteral(":/icons/save.svg")));
    Ui->SaveButton->setIconSize(SmallIconSize);
    Ui->CancelButton->setIcon(QIcon(QStringLiteral(":/icons/close.svg")));
    Ui->CancelButton->setIconSize(SmallIconSize);
    SetReleaseUpdateStatus(QString(), QStringLiteral("idle"));
    Ui->TtsBackendModeComboBox->setView(new QListView(Ui->TtsBackendModeComboBox));
    Ui->GptSovitsIdleTimeoutMinutesComboBox->setView(new QListView(Ui->GptSovitsIdleTimeoutMinutesComboBox));
    Ui->GptSovitsIdleTimeoutMinutesComboBox->setInsertPolicy(QComboBox::NoInsert);
    if (QLineEdit* IdleTimeoutLineEdit = Ui->GptSovitsIdleTimeoutMinutesComboBox->lineEdit())
    {
        IdleTimeoutLineEdit->setObjectName(QStringLiteral("GptSovitsIdleTimeoutMinutesLineEdit"));
        IdleTimeoutLineEdit->setTextMargins(0, 0, 0, 0);
        IdleTimeoutLineEdit->setValidator(new QIntValidator(1, 1440, Ui->GptSovitsIdleTimeoutMinutesComboBox));
    }
    else
    {
        qWarning() << "GPT-SoVITS idle timeout combo box must be editable to accept custom values.";
    }
    Ui->InterfaceLanguageComboBox->setView(new QListView(Ui->InterfaceLanguageComboBox));

    BackendHealthStatusLabel = new QLabel(tr("Not checked yet"), this);
    BackendHealthStatusLabel->setObjectName(QStringLiteral("BackendHealthStatusLabel"));
    BackendHealthStatusLabel->setMinimumHeight(34);
    BackendHealthStatusLabel->setWordWrap(true);
    ApplyBackendHealthStatusStyle(QStringLiteral("unknown"));

    BackendHealthCheckButton = new QToolButton(this);
    BackendHealthCheckButton->setObjectName(QStringLiteral("BackendHealthCheckButton"));
    BackendHealthCheckButton->setIcon(QIcon(QStringLiteral(":/icons/refresh.svg")));
    BackendHealthCheckButton->setIconSize(SmallIconSize);
    BackendHealthCheckButton->setMinimumSize(38, 38);
    BackendHealthCheckButton->setMaximumSize(38, 38);
    BackendHealthCheckButton->setToolTip(tr("Check backend connection"));

    QHBoxLayout* BackendHealthStatusLayout = new QHBoxLayout();
    BackendHealthStatusLayout->setSpacing(8);
    BackendHealthStatusLayout->setContentsMargins(0, 0, 0, 0);
    BackendHealthStatusLayout->addWidget(BackendHealthStatusLabel, 1);
    BackendHealthStatusLayout->addWidget(BackendHealthCheckButton);
    Ui->TtsFormLayout->insertRow(2, tr("Backend status"), BackendHealthStatusLayout);

    SetupAiOptimizeSection();
    SetupDataSection();

    Ui->TtsBackendModeComboBox->addItem(QStringLiteral("Mock diagnostics"), QStringLiteral("mock"));
    Ui->TtsBackendModeComboBox->addItem(QStringLiteral("HTTP backend"), QStringLiteral("http"));
    Ui->InterfaceLanguageComboBox->addItem(QStringLiteral("繁體中文"), QStringLiteral("zh-TW"));
    Ui->InterfaceLanguageComboBox->addItem(QStringLiteral("简体中文"), QStringLiteral("zh-CN"));
    Ui->InterfaceLanguageComboBox->addItem(QStringLiteral("English"), QStringLiteral("en"));
    Ui->InterfaceLanguageComboBox->addItem(QStringLiteral("日本語"), QStringLiteral("ja"));

    BackgroundTriggerLanguageStrategyComboBox = new QComboBox(Ui->GeneralScrollContent);
    BackgroundTriggerLanguageStrategyComboBox->setView(new QListView(BackgroundTriggerLanguageStrategyComboBox));
    BackgroundTriggerLanguageStrategyComboBox->addItem(tr("Prefer language configuration"), QStringLiteral("language-config-first"));
    BackgroundTriggerLanguageStrategyComboBox->addItem(tr("Do not switch automatically"), QStringLiteral("none"));
    BackgroundTriggerLanguageStrategyComboBox->setToolTip(tr("When the app is in the background, the hotkey switches to the detected language if the current character has a complete tone configuration."));

    PanelTriggerLanguageStrategyComboBox = new QComboBox(Ui->GeneralScrollContent);
    PanelTriggerLanguageStrategyComboBox->setView(new QListView(PanelTriggerLanguageStrategyComboBox));
    PanelTriggerLanguageStrategyComboBox->addItem(tr("Do not switch automatically"), QStringLiteral("none"));
    PanelTriggerLanguageStrategyComboBox->addItem(tr("Prefer language configuration"), QStringLiteral("language-config-first"));
    PanelTriggerLanguageStrategyComboBox->setToolTip(tr("When the panel is visible, disabling automatic switching preserves the character language selected manually."));

    Ui->AppearanceFormLayout->addRow(tr("Background trigger language"), BackgroundTriggerLanguageStrategyComboBox);
    Ui->AppearanceFormLayout->addRow(tr("Panel trigger language"), PanelTriggerLanguageStrategyComboBox);

    Ui->LogLevelFilterComboBox->setView(new QListView(Ui->LogLevelFilterComboBox));
    Ui->LogScopeFilterComboBox->setView(new QListView(Ui->LogScopeFilterComboBox));
    Ui->LogLevelFilterComboBox->addItem(tr("All levels"), -1);
    Ui->LogLevelFilterComboBox->addItem(QStringLiteral("Ready"), static_cast<int>(Domain::AppStatusLevel::Ready));
    Ui->LogLevelFilterComboBox->addItem(QStringLiteral("Loading"), static_cast<int>(Domain::AppStatusLevel::Loading));
    Ui->LogLevelFilterComboBox->addItem(QStringLiteral("Warning"), static_cast<int>(Domain::AppStatusLevel::Warning));
    Ui->LogLevelFilterComboBox->addItem(QStringLiteral("Error"), static_cast<int>(Domain::AppStatusLevel::Error));
    Ui->LogScopeFilterComboBox->addItem(tr("All sources"), -1);
    Ui->LogScopeFilterComboBox->addItem(QStringLiteral("Reading"), static_cast<int>(Domain::AppStatusScope::Reading));
    Ui->LogScopeFilterComboBox->addItem(QStringLiteral("Backend"), static_cast<int>(Domain::AppStatusScope::Backend));
    Ui->LogScopeFilterComboBox->addItem(QStringLiteral("TTS"), static_cast<int>(Domain::AppStatusScope::Tts));
    Ui->LogScopeFilterComboBox->addItem(QStringLiteral("Playback"), static_cast<int>(Domain::AppStatusScope::Playback));
    Ui->LogScopeFilterComboBox->addItem(QStringLiteral("Capture"), static_cast<int>(Domain::AppStatusScope::Capture));
    Ui->LogScopeFilterComboBox->addItem(QStringLiteral("Model"), static_cast<int>(Domain::AppStatusScope::ModelLibrary));
    Ui->LogScopeFilterComboBox->addItem(QStringLiteral("Settings"), static_cast<int>(Domain::AppStatusScope::Settings));
    Ui->LogScopeFilterComboBox->addItem(QStringLiteral("System"), static_cast<int>(Domain::AppStatusScope::System));
    if constexpr (!BuildConfig::IS_SHIPPING)
    {
        Ui->LogScopeFilterComboBox->addItem(QStringLiteral("Debug"), static_cast<int>(Domain::AppStatusScope::Debug));
    }
    LogModel        = new AppLogListModel(this);
    LogProxyModel   = new AppLogFilterProxyModel(this);
    LogItemDelegate = new AppLogItemDelegate(this);
    LogProxyModel->setSourceModel(LogModel);
    Ui->LogConsoleListView->setModel(LogProxyModel);
    Ui->LogConsoleListView->setItemDelegate(LogItemDelegate);
    Ui->LogConsoleListView->setMouseTracking(true);
    Ui->LogConsoleListView->setUniformItemSizes(true);
    Ui->LogConsoleListView->setWordWrap(false);
    Ui->LogConsoleListView->setTextElideMode(Qt::ElideNone);
    Ui->LogConsoleListView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    Ui->LogConsoleListView->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    Ui->LogConsoleListView->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    Ui->LogConsoleListView->setVerticalScrollMode(QAbstractItemView::ScrollPerItem);
    Ui->LogConsoleListView->setLayoutMode(QListView::Batched);
    Ui->LogConsoleListView->setBatchSize(64);
    Ui->LogConsoleListView->viewport()->installEventFilter(this);
    LogAutoScrollTimer = new QTimer(this);
    LogAutoScrollTimer->setInterval(80);
    LogAutoScrollTimer->setSingleShot(true);
    connect(LogAutoScrollTimer, &QTimer::timeout, this, [this]()
    {
        if (bLogFollowTailEnabled)
        {
            ScrollLogToBottomNow();
        }
        bLogAutoScrollPending = false;
    });

    if (QScrollBar* VerticalScrollBar = Ui->LogConsoleListView->verticalScrollBar())
    {
        connect(VerticalScrollBar, &QScrollBar::rangeChanged, this, [this](int /*Minimum*/, int /*Maximum*/)
        {
            if (bLogFollowTailEnabled && LogAutoScrollTimer != nullptr)
            {
                LogAutoScrollTimer->start();
            }
        });

        connect(VerticalScrollBar, &QScrollBar::valueChanged, this, [this](int /*Value*/)
        {
            if (bIsAutoScrollingLog)
            {
                return;
            }

            if (IsLogScrolledToBottom())
            {
                bLogFollowTailEnabled = true;
                return;
            }

            if (bLogFollowTailEnabled)
            {
                CancelLogStickyScroll();
            }
        });

        connect(VerticalScrollBar, &QScrollBar::sliderPressed, this, &SettingsWindow::CancelLogStickyScroll);
        connect(VerticalScrollBar, &QScrollBar::actionTriggered, this, [this](int Action)
        {
            if (!bIsAutoScrollingLog && Action != QAbstractSlider::SliderNoAction)
            {
                CancelLogStickyScroll();
            }
        });
    }

    QAction* CopyLogAction = new QAction(this);
    CopyLogAction->setShortcut(QKeySequence::Copy);
    CopyLogAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    Ui->LogConsoleListView->addAction(CopyLogAction);
    connect(CopyLogAction, &QAction::triggered, this, &SettingsWindow::CopySelectedLogLines);

    Ui->PthModelPathLineEdit->setReadOnly(true);
    Ui->CkptModelPathLineEdit->setReadOnly(true);
    Ui->PthModelPathLineEdit->setAcceptDrops(true);
    Ui->CkptModelPathLineEdit->setAcceptDrops(true);
    Ui->PthModelPathLineEdit->setProperty("filePath", QString());
    Ui->CkptModelPathLineEdit->setProperty("filePath", QString());
    Ui->PthModelPathLineEdit->setContextMenuPolicy(Qt::CustomContextMenu);
    Ui->CkptModelPathLineEdit->setContextMenuPolicy(Qt::CustomContextMenu);
    Ui->PthModelPathLineEdit->installEventFilter(this);
    Ui->CkptModelPathLineEdit->installEventFilter(this);
    Ui->HotkeyButton->installEventFilter(this);
    Ui->PthModelPathLineEdit->setPlaceholderText(tr("Drag a .pth model here"));
    Ui->CkptModelPathLineEdit->setPlaceholderText(tr("Drag a .ckpt model here"));
    Ui->SynthesisRateSlider->setSingleStep(1);
    Ui->SynthesisRateSlider->setPageStep(10);
    Ui->VoiceRateSlider->setSingleStep(1);
    Ui->VoiceRateSlider->setPageStep(10);
    Ui->SynthesisTemperatureSlider->setSingleStep(1);
    Ui->SynthesisTemperatureSlider->setPageStep(10);
    UpdateSynthesisParameterLabels();
    UpdateSaveButtonState();

    connect(Ui->CloseButton, &QToolButton::clicked, this, &SettingsWindow::HandleCancelClicked);
    connect(Ui->SaveButton, &QPushButton::clicked, this, &SettingsWindow::HandleSaveClicked);
    connect(Ui->CancelButton, &QPushButton::clicked, this, &SettingsWindow::HandleCancelClicked);
    connect(Ui->AddCharacterButton, &QPushButton::clicked, this, &SettingsWindow::AddCharacter);
    connect(Ui->RemoveCharacterButton, &QPushButton::clicked, this, &SettingsWindow::RemoveCurrentCharacter);
    connect(Ui->RefreshCharacterButton, &QToolButton::clicked, this, &SettingsWindow::ReloadModelLibrary);
    connect(Ui->AddVoiceButton, &QPushButton::clicked, this, [this]()
    {
        AddVoicePreset();
    });
    connect(Ui->HotkeyButton, &QPushButton::clicked, this, &SettingsWindow::BeginHotkeyRecording);
    connect(Ui->AutoStartReadingAfterHotkeyCaptureCheckBox, &QCheckBox::toggled, this, &SettingsWindow::MarkUnsavedChanges);
    connect(Ui->CharacterListWidget, &QListWidget::currentRowChanged, this, &SettingsWindow::HandleCharacterChanged);
    connect(Ui->CharacterNameLineEdit, &QLineEdit::textChanged, this, &SettingsWindow::HandleCharacterNameChanged);
    connect(Ui->BackendApiLineEdit, &QLineEdit::textChanged, this, [this](const QString& /*Text*/)
    {
        MarkUnsavedChanges();
        SetBackendHealthStatus(Domain::BackendHealthResult {});
    });
    connect(BackendHealthCheckButton, &QToolButton::clicked, this, [this]()
    {
        const QString BackendApiUrl = Ui->BackendApiLineEdit->text().trimmed();
        SetBackendHealthChecking(BackendApiUrl);
        emit BackendHealthCheckRequested(BackendApiUrl);
    });
    connect(Ui->AutoStartBackendServerCheckBox, &QCheckBox::toggled, this, &SettingsWindow::MarkUnsavedChanges);
    connect(Ui->AutoStartGptSovitsCheckBox, &QCheckBox::toggled, this, &SettingsWindow::MarkUnsavedChanges);
    connect(Ui->GptSovitsApiLineEdit, &QLineEdit::textChanged, this, &SettingsWindow::MarkUnsavedChanges);
    connect(Ui->GptSovitsLaunchScriptLineEdit, &QLineEdit::textChanged, this, &SettingsWindow::MarkUnsavedChanges);
    connect(Ui->BrowseGptSovitsLaunchScriptButton, &QToolButton::clicked, this, &SettingsWindow::BrowseGptSovitsLaunchScript);
    connect(Ui->ReleaseGptSovitsWhenIdleCheckBox, &QCheckBox::toggled, this, [this]()
    {
        UpdateGptSovitsLifecycleControls();
        MarkUnsavedChanges();
    });
    connect(Ui->GptSovitsIdleTimeoutMinutesComboBox, &QComboBox::currentTextChanged, this, &SettingsWindow::MarkUnsavedChanges);
    connect(Ui->TtsBackendModeComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int /*Index*/)
    {
        MarkUnsavedChanges();
        UpdateBackendHealthControls();
    });
    connect(Ui->TtsRetryCountSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int /*Value*/)
    {
        MarkUnsavedChanges();
    });
    connect(Ui->InitialPreloadCountSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int /*Value*/)
    {
        MarkUnsavedChanges();
    });
    connect(Ui->MidReadPrefetchCountSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int /*Value*/)
    {
        MarkUnsavedChanges();
    });
    connect(Ui->AutoSkipFailedSegmentCheckBox, &QCheckBox::toggled, this, &SettingsWindow::MarkUnsavedChanges);
    connect(Ui->AutoShowLyricsCheckBox, &QCheckBox::toggled, this, &SettingsWindow::MarkUnsavedChanges);
    connect(Ui->InterfaceLanguageComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int /*Index*/)
    {
        MarkUnsavedChanges();
    });
    connect(BackgroundTriggerLanguageStrategyComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int /*Index*/)
    {
        MarkUnsavedChanges();
    });
    connect(PanelTriggerLanguageStrategyComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int /*Index*/)
    {
        MarkUnsavedChanges();
    });
    connect(Ui->StartWithWindowsCheckBox, &QCheckBox::toggled, this, &SettingsWindow::MarkUnsavedChanges);
    connect(Ui->MinimizeToTrayCheckBox, &QCheckBox::toggled, this, &SettingsWindow::MarkUnsavedChanges);
    connect(Ui->AlwaysOnTopCheckBox, &QCheckBox::toggled, this, &SettingsWindow::MarkUnsavedChanges);
    connect(Ui->PthModelPathLineEdit, &QLineEdit::textChanged, this, [this](const QString& /*NewPath*/)
    {
        if (bIsPopulating)
        {
            return;
        }

        LanguageModelSettings* Model = GetCurrentLanguageModel();
        if (Model != nullptr)
        {
            Model->PthModelPath = Ui->PthModelPathLineEdit->property("filePath").toString();
            MarkUnsavedChanges();
        }
    });
    connect(Ui->CkptModelPathLineEdit, &QLineEdit::textChanged, this, [this](const QString& /*NewPath*/)
    {
        if (bIsPopulating)
        {
            return;
        }

        LanguageModelSettings* Model = GetCurrentLanguageModel();
        if (Model != nullptr)
        {
            Model->CkptModelPath = Ui->CkptModelPathLineEdit->property("filePath").toString();
            MarkUnsavedChanges();
        }
    });
    connect(Ui->PthModelPathLineEdit, &QLineEdit::customContextMenuRequested, this, [this](const QPoint& Position)
    {
        ShowDropFieldContextMenu(Ui->PthModelPathLineEdit, Position);
    });
    connect(Ui->CkptModelPathLineEdit, &QLineEdit::customContextMenuRequested, this, [this](const QPoint& Position)
    {
        ShowDropFieldContextMenu(Ui->CkptModelPathLineEdit, Position);
    });
    connect(Ui->BrowsePthModelButton, &QToolButton::clicked, this, [this]()
    {
        BrowseAndImportModelFile(QStringLiteral("pth"));
    });
    connect(Ui->BrowseCkptModelButton, &QToolButton::clicked, this, [this]()
    {
        BrowseAndImportModelFile(QStringLiteral("ckpt"));
    });
    connect(Ui->CheckUpdateButton, &QPushButton::clicked, this, &SettingsWindow::BeginReleaseUpdateCheck);
    connect(Ui->OpenGitHubButton, &QPushButton::clicked, this, []()
    {
        QDesktopServices::openUrl(QUrl(QStringLiteral("https://github.com/RyuuMeow/MaidWhisper")));
    });
    connect(
        &ReleaseUpdateChecker,
        &Services::GitHubReleaseUpdateChecker::UpdateCheckCompleted,
        this,
        &SettingsWindow::HandleReleaseUpdateCheckCompleted);
    connect(Ui->LogLevelFilterComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int /*Index*/)
    {
        ApplyLogFilters();
    });
    connect(Ui->LogScopeFilterComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int /*Index*/)
    {
        ApplyLogFilters();
    });
    connect(Ui->LogSearchLineEdit, &QLineEdit::textChanged, this, [this](const QString& /*Text*/)
    {
        ApplyLogFilters();
    });
    connect(Ui->ClearLogButton, &QPushButton::clicked, this, [this]()
    {
        if (LogModel != nullptr)
        {
            LogModel->ClearEvents();
        }
    });
    connect(Ui->SynthesisRateSlider, &QSlider::valueChanged, this, [this](int Value)
    {
        UpdateSynthesisParameterLabels();
        if (bIsPopulating)
        {
            return;
        }

        LanguageModelSettings* Model = GetCurrentLanguageModel();
        if (Model != nullptr)
        {
            Model->SynthesisRate = static_cast<double>(Value) / 100.0;
            MarkUnsavedChanges();
        }
    });
    connect(Ui->VoiceRateSlider, &QSlider::valueChanged, this, [this](int Value)
    {
        UpdateSynthesisParameterLabels();
        if (bIsPopulating)
        {
            return;
        }

        LanguageModelSettings* Model = GetCurrentLanguageModel();
        if (Model != nullptr)
        {
            Model->VoiceRate = static_cast<double>(Value) / 100.0;
            MarkUnsavedChanges();
        }
    });
    connect(Ui->SynthesisTemperatureSlider, &QSlider::valueChanged, this, [this](int Value)
    {
        UpdateSynthesisParameterLabels();
        if (bIsPopulating)
        {
            return;
        }

        LanguageModelSettings* Model = GetCurrentLanguageModel();
        if (Model != nullptr)
        {
            Model->Temperature = static_cast<double>(Value) / 100.0;
            MarkUnsavedChanges();
        }
    });
}

void SettingsWindow::SetupDataSection()
{
    DataNavButton = new QPushButton(tr("Data"), this);
    DataNavButton->setObjectName(QStringLiteral("DataNavButton"));
    DataNavButton->setMinimumHeight(38);
    DataNavButton->setCheckable(true);
    Ui->SidebarLayout->insertWidget(3, DataNavButton);

    DataPage = new QWidget(this);
    QVBoxLayout* DataPageLayout = new QVBoxLayout(DataPage);
    DataPageLayout->setSpacing(12);
    DataPageLayout->setContentsMargins(0, 0, 0, 0);

    QLabel* PageTitleLabel = new QLabel(tr("Data"), DataPage);
    PageTitleLabel->setObjectName(QStringLiteral("DataPageTitleLabel"));
    DataPageLayout->addWidget(PageTitleLabel);

    QScrollArea* DataScrollArea = new QScrollArea(DataPage);
    DataScrollArea->setFrameShape(QFrame::NoFrame);
    DataScrollArea->setWidgetResizable(true);

    QWidget* ScrollContent = new QWidget(DataScrollArea);
    QVBoxLayout* ScrollContentLayout = new QVBoxLayout(ScrollContent);
    ScrollContentLayout->setSpacing(16);
    ScrollContentLayout->setContentsMargins(0, 0, 8, 0);

    QFrame* CacheSectionFrame = new QFrame(ScrollContent);
    CacheSectionFrame->setObjectName(QStringLiteral("DataCacheSectionFrame"));
    CacheSectionFrame->setAttribute(Qt::WA_StyledBackground, true);
    QVBoxLayout* CacheLayout = new QVBoxLayout(CacheSectionFrame);
    CacheLayout->setSpacing(12);
    CacheLayout->setContentsMargins(18, 16, 18, 18);

    QLabel* CacheTitleLabel = new QLabel(tr("Cache"), CacheSectionFrame);
    CacheTitleLabel->setObjectName(QStringLiteral("DataSectionTitleLabel"));
    CacheLayout->addWidget(CacheTitleLabel);

    QLabel* CacheDescriptionLabel = new QLabel(
        tr("Generated audio cache can be cleared safely. This does not delete settings, characters, models, reference audio, or API keys."),
        CacheSectionFrame);
    CacheDescriptionLabel->setWordWrap(true);
    CacheLayout->addWidget(CacheDescriptionLabel);

    QLabel* CachePathCaptionLabel = new QLabel(tr("Location"), CacheSectionFrame);
    CachePathCaptionLabel->setObjectName(QStringLiteral("AudioCachePathCaptionLabel"));
    CacheLayout->addWidget(CachePathCaptionLabel);

    AudioCachePathValueLabel = new QLabel(CacheSectionFrame);
    AudioCachePathValueLabel->setObjectName(QStringLiteral("AudioCachePathValueLabel"));
    AudioCachePathValueLabel->setWordWrap(true);
    AudioCachePathValueLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    AudioCachePathValueLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    CacheLayout->addWidget(AudioCachePathValueLabel);

    QFormLayout* CacheFormLayout = new QFormLayout();
    CacheFormLayout->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    CacheFormLayout->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    CacheFormLayout->setHorizontalSpacing(14);
    CacheFormLayout->setVerticalSpacing(10);

    AudioCacheSizeValueLabel = new QLabel(tr("Unknown"), CacheSectionFrame);
    AudioCacheSizeValueLabel->setObjectName(QStringLiteral("AudioCacheSizeValueLabel"));

    CacheFormLayout->addRow(tr("Current size"), AudioCacheSizeValueLabel);
    CacheLayout->addLayout(CacheFormLayout);

    ClearAudioCacheButton = new QPushButton(tr("Clear cache"), CacheSectionFrame);
    ClearAudioCacheButton->setObjectName(QStringLiteral("ClearAudioCacheButton"));
    CacheLayout->addWidget(ClearAudioCacheButton, 0, Qt::AlignLeft);

    ClearCacheWhenPanelClosesCheckBox = new QCheckBox(tr("Clear cache when floating panel closes"), CacheSectionFrame);
    ClearCacheWhenPanelClosesCheckBox->setToolTip(
        tr("Closing the floating panel interrupts reading first, then clears generated audio cache."));
    CacheLayout->addWidget(ClearCacheWhenPanelClosesCheckBox);

    AudioCacheStatusLabel = new QLabel(tr("Ready"), CacheSectionFrame);
    AudioCacheStatusLabel->setObjectName(QStringLiteral("AudioCacheStatusLabel"));
    AudioCacheStatusLabel->setWordWrap(true);
    CacheLayout->addWidget(AudioCacheStatusLabel);
    SetAudioCacheStatus(tr("Ready"), QStringLiteral("ready"));

    ScrollContentLayout->addWidget(CacheSectionFrame);
    ScrollContentLayout->addStretch(1);
    DataScrollArea->setWidget(ScrollContent);
    DataPageLayout->addWidget(DataScrollArea);
    DataPageIndex = Ui->ContentStackedWidget->addWidget(DataPage);

    connect(ClearAudioCacheButton, &QPushButton::clicked, this, &SettingsWindow::ClearAudioCacheRequested);
    connect(ClearCacheWhenPanelClosesCheckBox, &QCheckBox::toggled, this, &SettingsWindow::MarkUnsavedChanges);
}

void SettingsWindow::SetupAiOptimizeSection()
{
    LlmNavButton = new QPushButton(tr("LLM settings"), this);
    LlmNavButton->setObjectName(QStringLiteral("LlmNavButton"));
    LlmNavButton->setMinimumHeight(38);
    LlmNavButton->setCheckable(true);
    Ui->SidebarLayout->insertWidget(2, LlmNavButton);

    LlmPage = new QWidget(this);
    QVBoxLayout* LlmPageLayout = new QVBoxLayout(LlmPage);
    LlmPageLayout->setSpacing(12);
    LlmPageLayout->setContentsMargins(0, 0, 0, 0);

    QLabel* PageTitleLabel = new QLabel(tr("LLM settings"), LlmPage);
    PageTitleLabel->setObjectName(QStringLiteral("LlmPageTitleLabel"));
    LlmPageLayout->addWidget(PageTitleLabel);

    QScrollArea* LlmScrollArea = new QScrollArea(LlmPage);
    LlmScrollArea->setFrameShape(QFrame::NoFrame);
    LlmScrollArea->setWidgetResizable(true);

    QWidget* ScrollContent = new QWidget(LlmScrollArea);
    QVBoxLayout* ScrollContentLayout = new QVBoxLayout(ScrollContent);
    ScrollContentLayout->setSpacing(16);
    ScrollContentLayout->setContentsMargins(0, 0, 8, 0);

    LlmConfigSectionFrame = new QFrame(ScrollContent);
    LlmConfigSectionFrame->setObjectName(QStringLiteral("LlmConfigSectionFrame"));
    LlmConfigSectionFrame->setAttribute(Qt::WA_StyledBackground, true);
    QVBoxLayout* ConfigLayout = new QVBoxLayout(LlmConfigSectionFrame);
    ConfigLayout->setSpacing(12);
    ConfigLayout->setContentsMargins(18, 16, 18, 18);
    QLabel* ConfigTitleLabel = new QLabel(tr("LLM configuration"), LlmConfigSectionFrame);
    ConfigTitleLabel->setObjectName(QStringLiteral("LlmSectionTitleLabel"));
    ConfigLayout->addWidget(ConfigTitleLabel);

    QFormLayout* ConfigFormLayout = new QFormLayout();
    ConfigFormLayout->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    ConfigFormLayout->setLabelAlignment(Qt::AlignRight | Qt::AlignTrailing | Qt::AlignVCenter);
    ConfigFormLayout->setHorizontalSpacing(14);
    ConfigFormLayout->setVerticalSpacing(10);

    LlmProviderComboBox = new QComboBox(LlmConfigSectionFrame);
    LlmProviderComboBox->setView(new QListView(LlmProviderComboBox));
    PopulateLlmProviderComboBox();

    LlmEndpointLineEdit = new QLineEdit(LlmConfigSectionFrame);
    LlmEndpointLineEdit->setPlaceholderText(tr("https://api.openai.com/v1 or http://127.0.0.1:1234/v1"));

    LlmModelComboBox = new QComboBox(LlmConfigSectionFrame);
    LlmModelComboBox->setView(new QListView(LlmModelComboBox));
    LlmModelComboBox->setEditable(true);
    LlmModelComboBox->setInsertPolicy(QComboBox::NoInsert);
    LlmModelComboBox->setPlaceholderText(tr("Select or enter a model name"));

    QWidget* ModelFieldWidget = new QWidget(LlmConfigSectionFrame);
    QHBoxLayout* ModelFieldLayout = new QHBoxLayout(ModelFieldWidget);
    ModelFieldLayout->setContentsMargins(0, 0, 0, 0);
    ModelFieldLayout->setSpacing(8);
    ModelFieldLayout->addWidget(LlmModelComboBox, 1);
    LlmModelDiscoveryRefreshButton = new QToolButton(ModelFieldWidget);
    LlmModelDiscoveryRefreshButton->setObjectName(QStringLiteral("LlmModelDiscoveryRefreshButton"));
    LlmModelDiscoveryRefreshButton->setIcon(QIcon(QStringLiteral(":/icons/refresh.svg")));
    LlmModelDiscoveryRefreshButton->setToolTip(tr("Fetch model list again"));
    ModelFieldLayout->addWidget(LlmModelDiscoveryRefreshButton);

    LlmApiKeyLineEdit = new QLineEdit(LlmConfigSectionFrame);
    LlmApiKeyLineEdit->setEchoMode(QLineEdit::Password);
    LlmApiKeyLineEdit->setPlaceholderText(tr("Stored securely in Windows Credential Manager; local providers may leave this blank"));

    LlmModelDiscoveryStatusLabel = new QLabel(LlmConfigSectionFrame);
    LlmModelDiscoveryStatusLabel->setObjectName(QStringLiteral("LlmModelDiscoveryStatusLabel"));
    LlmModelDiscoveryStatusLabel->setWordWrap(true);

    ConfigFormLayout->addRow(QStringLiteral("Provider"), LlmProviderComboBox);
    ConfigFormLayout->addRow(QStringLiteral("Endpoint"), LlmEndpointLineEdit);
    ConfigFormLayout->addRow(QStringLiteral("Model"), ModelFieldWidget);
    ConfigFormLayout->addRow(QString(), LlmModelDiscoveryStatusLabel);
    ConfigFormLayout->addRow(QStringLiteral("API key"), LlmApiKeyLineEdit);
    ConfigLayout->addLayout(ConfigFormLayout);
    ScrollContentLayout->addWidget(LlmConfigSectionFrame);

    AiPersonaSectionFrame = new QFrame(ScrollContent);
    AiPersonaSectionFrame->setObjectName(QStringLiteral("AiPersonaSectionFrame"));
    AiPersonaSectionFrame->setAttribute(Qt::WA_StyledBackground, true);
    QVBoxLayout* PersonaLayout = new QVBoxLayout(AiPersonaSectionFrame);
    PersonaLayout->setSpacing(12);
    PersonaLayout->setContentsMargins(18, 16, 18, 18);
    QLabel* PersonaTitleLabel = new QLabel(tr("AI character voice"), AiPersonaSectionFrame);
    PersonaTitleLabel->setObjectName(QStringLiteral("LlmSectionTitleLabel"));
    PersonaLayout->addWidget(PersonaTitleLabel);
    AiPersonaEnabledCheckBox = new QCheckBox(tr("Enable AI character voice preprocessing"), AiPersonaSectionFrame);
    PersonaLayout->addWidget(AiPersonaEnabledCheckBox);
    AiPersonaFieldsFrame = new QFrame(AiPersonaSectionFrame);
    AiPersonaFieldsFrame->setObjectName(QStringLiteral("LlmDisabledFieldFrame"));
    QVBoxLayout* PersonaFieldsLayout = new QVBoxLayout(AiPersonaFieldsFrame);
    PersonaFieldsLayout->setContentsMargins(12, 10, 12, 10);
    QLabel* PersonaNoteLabel = new QLabel(tr("The AI character voice field is available in the character details section of Model management."), AiPersonaFieldsFrame);
    PersonaNoteLabel->setObjectName(QStringLiteral("AiPersonaFieldLabel"));
    PersonaNoteLabel->setWordWrap(true);
    PersonaFieldsLayout->addWidget(PersonaNoteLabel);
    QHBoxLayout* CreativityHeaderLayout = new QHBoxLayout();
    CreativityHeaderLayout->setContentsMargins(0, 4, 0, 0);
    QLabel* CreativityTitleLabel = new QLabel(tr("Creativity"), AiPersonaFieldsFrame);
    CreativityTitleLabel->setObjectName(QStringLiteral("AiPersonaFieldLabel"));
    CreativityHeaderLayout->addWidget(CreativityTitleLabel);
    CreativityHeaderLayout->addStretch(1);
    AiPersonaCreativityValueLabel = new QLabel(AiPersonaFieldsFrame);
    AiPersonaCreativityValueLabel->setObjectName(QStringLiteral("AiPersonaCreativityValueLabel"));
    CreativityHeaderLayout->addWidget(AiPersonaCreativityValueLabel);
    PersonaFieldsLayout->addLayout(CreativityHeaderLayout);
    const std::vector<Services::PersonaCreativityLevel> CreativityLevels =
        Services::PersonaCreativityRepository::LoadLevels();
    AiPersonaCreativitySlider = new QSlider(Qt::Horizontal, AiPersonaFieldsFrame);
    AiPersonaCreativitySlider->setObjectName(QStringLiteral("AiPersonaCreativitySlider"));
    AiPersonaCreativitySlider->setRange(
        CreativityLevels.empty() ? 0 : CreativityLevels.front().Value,
        CreativityLevels.empty() ? 3 : CreativityLevels.back().Value);
    AiPersonaCreativitySlider->setSingleStep(1);
    AiPersonaCreativitySlider->setPageStep(1);
    AiPersonaCreativitySlider->setTickPosition(QSlider::TicksBelow);
    AiPersonaCreativitySlider->setTickInterval(1);
    AiPersonaCreativitySlider->setToolTip(tr("Adjust how strongly AI applies the character voice while preserving the original meaning."));
    PersonaFieldsLayout->addWidget(AiPersonaCreativitySlider);
    QWidget* CreativityLabelRow = new QWidget(AiPersonaFieldsFrame);
    QHBoxLayout* CreativityLabelLayout = new QHBoxLayout(CreativityLabelRow);
    CreativityLabelLayout->setContentsMargins(0, 0, 0, 0);
    for (const Services::PersonaCreativityLevel& CreativityLevel : CreativityLevels)
    {
        QLabel* LevelLabel = new QLabel(tr(qPrintable(CreativityLevel.Label)), CreativityLabelRow);
        LevelLabel->setObjectName(QStringLiteral("AiPersonaCreativityTickLabel"));
        LevelLabel->setAlignment(Qt::AlignCenter);
        CreativityLabelLayout->addWidget(LevelLabel, 1);
    }
    PersonaFieldsLayout->addWidget(CreativityLabelRow);
    AiPersonaCreativityDescriptionLabel = new QLabel(AiPersonaFieldsFrame);
    AiPersonaCreativityDescriptionLabel->setObjectName(QStringLiteral("AiPersonaCreativityDescriptionLabel"));
    AiPersonaCreativityDescriptionLabel->setWordWrap(true);
    PersonaFieldsLayout->addWidget(AiPersonaCreativityDescriptionLabel);
    PersonaLayout->addWidget(AiPersonaFieldsFrame);
    ScrollContentLayout->addWidget(AiPersonaSectionFrame);

    AiTranslationSectionFrame = new QFrame(ScrollContent);
    AiTranslationSectionFrame->setObjectName(QStringLiteral("AiTranslationSectionFrame"));
    AiTranslationSectionFrame->setAttribute(Qt::WA_StyledBackground, true);
    QVBoxLayout* TranslationLayout = new QVBoxLayout(AiTranslationSectionFrame);
    TranslationLayout->setSpacing(12);
    TranslationLayout->setContentsMargins(18, 16, 18, 18);
    QLabel* TranslationTitleLabel = new QLabel(tr("AI translation"), AiTranslationSectionFrame);
    TranslationTitleLabel->setObjectName(QStringLiteral("LlmSectionTitleLabel"));
    TranslationLayout->addWidget(TranslationTitleLabel);
    AiTranslationEnabledCheckBox = new QCheckBox(tr("Translate input text"), AiTranslationSectionFrame);
    TranslationLayout->addWidget(AiTranslationEnabledCheckBox);
    AiTranslationFieldsFrame = new QFrame(AiTranslationSectionFrame);
    AiTranslationFieldsFrame->setObjectName(QStringLiteral("LlmInlineFieldFrame"));
    QFormLayout* TranslationFieldsLayout = new QFormLayout(AiTranslationFieldsFrame);
    TranslationFieldsLayout->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    TranslationFieldsLayout->setLabelAlignment(Qt::AlignRight | Qt::AlignTrailing | Qt::AlignVCenter);
    TranslationFieldsLayout->setContentsMargins(0, 0, 0, 0);
    AiChinesePreferenceComboBox = new QComboBox(AiTranslationFieldsFrame);
    AiChinesePreferenceComboBox->setView(new QListView(AiChinesePreferenceComboBox));
    AiChinesePreferenceComboBox->addItem(tr("Traditional Chinese"), QStringLiteral("traditional"));
    AiChinesePreferenceComboBox->addItem(tr("Simplified Chinese"), QStringLiteral("simplified"));
    TranslationFieldsLayout->addRow(tr("Chinese preference"), AiChinesePreferenceComboBox);
    TranslationLayout->addWidget(AiTranslationFieldsFrame);
    ScrollContentLayout->addWidget(AiTranslationSectionFrame);
    ScrollContentLayout->addStretch(1);

    LlmScrollArea->setWidget(ScrollContent);
    LlmPageLayout->addWidget(LlmScrollArea);
    LlmPageIndex = Ui->ContentStackedWidget->addWidget(LlmPage);

    CharacterPersonalityFieldLabel = new QLabel(tr("AI character voice"), Ui->ModelDetailFrame);
    CharacterPersonalityTextEdit = new QTextEdit(Ui->ModelDetailFrame);
    CharacterPersonalityTextEdit->setObjectName(QStringLiteral("CharacterPersonalityTextEdit"));
    CharacterPersonalityTextEdit->setMinimumHeight(82);
    CharacterPersonalityTextEdit->setMaximumHeight(118);
    CharacterPersonalityTextEdit->setPlaceholderText(tr("For example: gentle, calm, witty, formal, or conversational"));
    Ui->ModelDetailFormLayout->insertRow(0, CharacterPersonalityFieldLabel, CharacterPersonalityTextEdit);

    LlmModelDiscoveryDebounceTimer = new QTimer(this);
    LlmModelDiscoveryDebounceTimer->setSingleShot(true);
    LlmModelDiscoveryDebounceTimer->setInterval(400);

    connect(AiPersonaEnabledCheckBox, &QCheckBox::toggled, this, [this](bool /*bChecked*/)
    {
        MarkUnsavedChanges();
        UpdateAiOptimizeControls();
    });
    connect(AiPersonaCreativitySlider, &QSlider::valueChanged, this, [this](int /*Value*/)
    {
        MarkUnsavedChanges();
        UpdatePersonaCreativityLabel();
    });
    connect(AiTranslationEnabledCheckBox, &QCheckBox::toggled, this, [this](bool /*bChecked*/)
    {
        MarkUnsavedChanges();
        UpdateAiOptimizeControls();
    });
    connect(LlmProviderComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int /*Index*/)
    {
        ApplySelectedLlmProviderPreset();
        MarkUnsavedChanges();
    });
    connect(LlmEndpointLineEdit, &QLineEdit::textChanged, this, [this]()
    {
        MarkUnsavedChanges();
        ScheduleLlmModelDiscovery();
    });
    connect(LlmModelComboBox, &QComboBox::currentTextChanged, this, &SettingsWindow::MarkUnsavedChanges);
    connect(LlmApiKeyLineEdit, &QLineEdit::textChanged, this, [this]()
    {
        MarkUnsavedChanges();
        ScheduleLlmModelDiscovery();
    });
    connect(LlmModelDiscoveryRefreshButton, &QToolButton::clicked, this, &SettingsWindow::RequestLlmModelDiscovery);
    connect(LlmModelDiscoveryDebounceTimer, &QTimer::timeout, this, &SettingsWindow::RequestLlmModelDiscovery);
    connect(
        &LlmProviderRepository,
        &Services::LlmProviderRepository::ModelDiscoveryCompleted,
        this,
        &SettingsWindow::HandleLlmModelDiscoveryCompleted);
    connect(AiChinesePreferenceComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int /*Index*/)
    {
        MarkUnsavedChanges();
    });
    connect(CharacterPersonalityTextEdit, &QTextEdit::textChanged, this, [this]()
    {
        if (bIsPopulating)
        {
            return;
        }

        CharacterProfile* Character = GetCurrentCharacter();
        if (Character != nullptr)
        {
            Character->Personality = CharacterPersonalityTextEdit->toPlainText();
            MarkUnsavedChanges();
        }
    });

    ApplySelectedLlmProviderPreset();
    ScheduleLlmModelDiscovery();
    UpdatePersonaCreativityLabel();
    UpdateAiOptimizeControls();
}

void SettingsWindow::SetupNavigation()
{
    const QSize NavigationIconSize(18, 18);
    auto ApplyNavigationIcon = [NavigationIconSize](QPushButton* Button, const QString& IconPath)
    {
        if (Button == nullptr)
        {
            return;
        }

        Button->setIcon(QIcon(IconPath));
        Button->setIconSize(NavigationIconSize);
    };

    ApplyNavigationIcon(Ui->GeneralNavButton, QStringLiteral(":/icons/settings.svg"));
    ApplyNavigationIcon(Ui->SystemNavButton, QStringLiteral(":/icons/sidebar-system.svg"));
    ApplyNavigationIcon(LlmNavButton, QStringLiteral(":/icons/sidebar-llm.svg"));
    ApplyNavigationIcon(DataNavButton, QStringLiteral(":/icons/sidebar-data.svg"));
    ApplyNavigationIcon(Ui->ModelsNavButton, QStringLiteral(":/icons/sidebar-model.svg"));
    ApplyNavigationIcon(Ui->AboutNavButton, QStringLiteral(":/icons/sidebar-about.svg"));
    ApplyNavigationIcon(Ui->LogNavButton, QStringLiteral(":/icons/sidebar-log.svg"));

    NavigationButtonGroup = new QButtonGroup(this);
    NavigationButtonGroup->setExclusive(true);
    NavigationButtonGroup->addButton(Ui->GeneralNavButton, GeneralPageIndex);
    NavigationButtonGroup->addButton(Ui->SystemNavButton, SystemPageIndex);
    if (LlmNavButton != nullptr && LlmPageIndex >= 0)
    {
        NavigationButtonGroup->addButton(LlmNavButton, LlmPageIndex);
    }
    if (DataNavButton != nullptr && DataPageIndex >= 0)
    {
        NavigationButtonGroup->addButton(DataNavButton, DataPageIndex);
    }
    NavigationButtonGroup->addButton(Ui->ModelsNavButton, ModelsPageIndex);
    NavigationButtonGroup->addButton(Ui->AboutNavButton, AboutPageIndex);
    NavigationButtonGroup->addButton(Ui->LogNavButton, LogPageIndex);

    connect(NavigationButtonGroup, &QButtonGroup::idClicked, this, [this](int PageIndex)
    {
        SetActiveNavigationIndex(PageIndex);
    });

    LanguageButtonGroup = new QButtonGroup(this);
    LanguageButtonGroup->setExclusive(true);
    LanguageButtonGroup->addButton(Ui->ZhLanguageButton, 0);
    LanguageButtonGroup->addButton(Ui->EnLanguageButton, 1);
    LanguageButtonGroup->addButton(Ui->JaLanguageButton, 2);

    connect(Ui->ZhLanguageButton, &QPushButton::clicked, this, [this]()
    {
        HandleLanguageChanged(QStringLiteral("zh"));
    });
    connect(Ui->EnLanguageButton, &QPushButton::clicked, this, [this]()
    {
        HandleLanguageChanged(QStringLiteral("en"));
    });
    connect(Ui->JaLanguageButton, &QPushButton::clicked, this, [this]()
    {
        HandleLanguageChanged(QStringLiteral("ja"));
    });

    SetActiveNavigationIndex(GeneralPageIndex);
}

void SettingsWindow::MoveToDefaultPosition()
{
    const QScreen* Screen = QGuiApplication::primaryScreen();
    if (Screen == nullptr)
    {
        return;
    }

    const QRect AvailableGeometry = Screen->availableGeometry();
    const int   TargetX           = AvailableGeometry.center().x() - (width() / 2);
    const int   TargetY           = AvailableGeometry.center().y() - (height() / 2);

    move(TargetX, TargetY);
}

void SettingsWindow::PopulateAllFields()
{
    bIsPopulating = true;

    bIsRecordingHotkey = false;
    HotkeyRecordingModifiers = Qt::NoModifier;
    SetHotkeyRecordingVisualState(false);
    Ui->HotkeyButton->setText(Settings.General.Hotkey);
    Ui->AutoStartReadingAfterHotkeyCaptureCheckBox->setChecked(
        Settings.InputBehavior.bAutoStartReadingAfterHotkeyCapture);
    Ui->BackendApiLineEdit->setText(Settings.General.BackendApiUrl);
    const int TtsBackendModeIndex = Ui->TtsBackendModeComboBox->findData(Settings.General.TtsBackendMode);
    Ui->TtsBackendModeComboBox->setCurrentIndex(TtsBackendModeIndex >= 0 ? TtsBackendModeIndex : 0);
    Ui->AutoStartBackendServerCheckBox->setChecked(Settings.General.bAutoStartBackendServer);
    Ui->AutoStartGptSovitsCheckBox->setChecked(Settings.General.bAutoStartGptSovits);
    Ui->GptSovitsApiLineEdit->setText(Settings.General.GptSovitsApiUrl);
    Ui->GptSovitsLaunchScriptLineEdit->setText(Settings.General.GptSovitsLaunchScriptPath);
    Ui->ReleaseGptSovitsWhenIdleCheckBox->setChecked(Settings.GptSovitsLifecycle.bReleaseWhenIdle);
    Ui->GptSovitsIdleTimeoutMinutesComboBox->setCurrentText(
        QString::number(std::clamp(Settings.GptSovitsLifecycle.IdleTimeoutMinutes, 1, 1440)));
    UpdateGptSovitsLifecycleControls();
    if (ClearCacheWhenPanelClosesCheckBox != nullptr)
    {
        ClearCacheWhenPanelClosesCheckBox->setChecked(Settings.Data.bClearCacheWhenFloatingPanelCloses);
    }
    Ui->TtsRetryCountSpinBox->setValue(Settings.Reading.MaxTtsRetryCount);
    Ui->InitialPreloadCountSpinBox->setValue(Settings.Reading.InitialPreloadCount);
    Ui->MidReadPrefetchCountSpinBox->setValue(Settings.Reading.MidReadPrefetchCount);
    Ui->AutoSkipFailedSegmentCheckBox->setChecked(Settings.Reading.bAutoSkipFailedSegments);
    if (AiPersonaEnabledCheckBox != nullptr)
    {
        AiPersonaEnabledCheckBox->setChecked(Settings.AiOptimize.bPersonaEnabled);
        if (AiPersonaCreativitySlider != nullptr)
        {
            AiPersonaCreativitySlider->setValue(Settings.AiOptimize.PersonaCreativityLevel);
            UpdatePersonaCreativityLabel();
        }
        if (AiTranslationEnabledCheckBox != nullptr)
        {
            AiTranslationEnabledCheckBox->setChecked(Settings.AiOptimize.bTranslationEnabled);
        }
        const int ProviderIndex = LlmProviderComboBox->findData(Settings.AiOptimize.Provider);
        LlmProviderComboBox->setCurrentIndex(ProviderIndex >= 0 ? ProviderIndex : 0);
        ApplySelectedLlmProviderPreset();
        LlmEndpointLineEdit->setText(Settings.AiOptimize.EndpointUrl);
        LlmModelComboBox->setCurrentText(Settings.AiOptimize.ModelName);
        LlmApiKeyLineEdit->setText(Settings.AiOptimize.ApiKey);
        if (AiChinesePreferenceComboBox != nullptr)
        {
            const int ChinesePreferenceIndex = AiChinesePreferenceComboBox->findData(Settings.AiOptimize.ChinesePreference);
            AiChinesePreferenceComboBox->setCurrentIndex(ChinesePreferenceIndex >= 0 ? ChinesePreferenceIndex : 0);
        }
        UpdateAiOptimizeControls();
    }
    Ui->AutoShowLyricsCheckBox->setChecked(Settings.General.bAutoShowLyricsOnReading);
    const int LanguageIndex = Ui->InterfaceLanguageComboBox->findData(Settings.General.InterfaceLanguage);
    Ui->InterfaceLanguageComboBox->setCurrentIndex(LanguageIndex >= 0 ? LanguageIndex : 0);
    if (BackgroundTriggerLanguageStrategyComboBox != nullptr)
    {
        const int StrategyIndex = BackgroundTriggerLanguageStrategyComboBox->findData(Settings.General.BackgroundTriggerLanguageStrategy);
        BackgroundTriggerLanguageStrategyComboBox->setCurrentIndex(StrategyIndex >= 0 ? StrategyIndex : 0);
    }
    if (PanelTriggerLanguageStrategyComboBox != nullptr)
    {
        const int StrategyIndex = PanelTriggerLanguageStrategyComboBox->findData(Settings.General.PanelTriggerLanguageStrategy);
        PanelTriggerLanguageStrategyComboBox->setCurrentIndex(StrategyIndex >= 0 ? StrategyIndex : 0);
    }

    Ui->StartWithWindowsCheckBox->setChecked(Settings.System.bStartWithWindows);
    Ui->MinimizeToTrayCheckBox->setChecked(Settings.System.bMinimizeToTrayOnClose);
    Ui->AlwaysOnTopCheckBox->setChecked(Settings.System.bAlwaysOnTop);
    Ui->VersionValueLabel->setText(QCoreApplication::applicationVersion());
    SetBackendHealthStatus(Domain::BackendHealthResult {});
    UpdateBackendHealthControls();

    PopulateCharacterList();
    PopulateCharacterDetail(CurrentCharacterIndex);

    bIsPopulating = false;
}

void SettingsWindow::PopulateCharacterList()
{
    Ui->CharacterListWidget->clear();

    for (int CharacterIndex = 0; CharacterIndex < static_cast<int>(Settings.Characters.size()); ++CharacterIndex)
    {
        const QString FallbackName = tr("Character %1").arg(CharacterIndex + 1);
        QString DisplayName = NormalizeDisplayName(Settings.Characters[static_cast<std::size_t>(CharacterIndex)].CharacterName, FallbackName);
        QListWidgetItem* Item = new QListWidgetItem(DisplayName);

        QFont Font = Item->font();
        Font.setPointSize(10);
        Font.setBold(true);

        Item->setFont(Font);
        Ui->CharacterListWidget->addItem(Item);
    }

    if (CurrentCharacterIndex >= 0)
    {
        Ui->CharacterListWidget->setCurrentRow(CurrentCharacterIndex);
    }
}

void SettingsWindow::PopulateCharacterDetail(int CharacterIndex)
{
    const bool bHasCharacter = CharacterIndex >= 0 && CharacterIndex < static_cast<int>(Settings.Characters.size());
    Ui->CharacterDetailStackedWidget->setCurrentIndex(bHasCharacter ? 1 : 0);
    Ui->RemoveCharacterButton->setEnabled(bHasCharacter);

    if (!bHasCharacter)
    {
        if (CharacterPersonalityTextEdit != nullptr)
        {
            CharacterPersonalityTextEdit->clear();
        }
        VoiceRows.clear();
        return;
    }

    bIsPopulating = true;

    const CharacterProfile& Character = Settings.Characters[static_cast<std::size_t>(CharacterIndex)];
    Ui->CharacterNameLineEdit->setText(Character.CharacterName);
    if (CharacterPersonalityTextEdit != nullptr)
    {
        CharacterPersonalityTextEdit->setPlainText(Character.Personality);
    }
    SetActiveLanguageCode(CurrentLanguage);
    PopulateModelFields(CurrentLanguage);
    PopulateVoiceRows(CurrentLanguage);

    bIsPopulating = false;
}

void SettingsWindow::PopulateModelFields(const QString& LanguageCode)
{
    const CharacterProfile* Character = GetCurrentCharacter();
    if (Character == nullptr)
    {
        Ui->PthModelPathLineEdit->clear();
        Ui->CkptModelPathLineEdit->clear();
        Ui->SynthesisRateSlider->setValue(100);
        Ui->VoiceRateSlider->setValue(100);
        Ui->SynthesisTemperatureSlider->setValue(100);
        UpdateSynthesisParameterLabels();
        return;
    }

    const LanguageModelSettings Model = Character->ModelsByLanguage.value(LanguageCode);
    Ui->PthModelPathLineEdit->setProperty("filePath", Model.PthModelPath);
    Ui->CkptModelPathLineEdit->setProperty("filePath", Model.CkptModelPath);
    Ui->PthModelPathLineEdit->setText(QFileInfo(Model.PthModelPath).fileName());
    Ui->CkptModelPathLineEdit->setText(QFileInfo(Model.CkptModelPath).fileName());
    Ui->SynthesisRateSlider->setValue(static_cast<int>(std::lround(Model.SynthesisRate * 100.0)));
    Ui->VoiceRateSlider->setValue(static_cast<int>(std::lround(Model.VoiceRate * 100.0)));
    Ui->SynthesisTemperatureSlider->setValue(static_cast<int>(std::lround(Model.Temperature * 100.0)));
    UpdateSynthesisParameterLabels();
}

void SettingsWindow::UpdateSynthesisParameterLabels()
{
    Ui->SynthesisRateValueLabel->setText(QString::number(
        static_cast<double>(Ui->SynthesisRateSlider->value()) / 100.0,
        'f',
        2));
    Ui->VoiceRateValueLabel->setText(QString::number(
        static_cast<double>(Ui->VoiceRateSlider->value()) / 100.0,
        'f',
        2));
    Ui->SynthesisTemperatureValueLabel->setText(QString::number(
        static_cast<double>(Ui->SynthesisTemperatureSlider->value()) / 100.0,
        'f',
        2));
}

void SettingsWindow::PopulateVoiceRows(const QString& LanguageCode)
{
    while (QLayoutItem* Item = Ui->VoiceListLayout->takeAt(0))
    {
        if (Item->widget() != nullptr)
        {
            Item->widget()->deleteLater();
        }
        delete Item;
    }

    VoiceRows.clear();

    const CharacterProfile* Character = GetCurrentCharacter();
    if (Character == nullptr)
    {
        return;
    }

    const std::vector<VoicePreset> Voices = Character->VoicesByLanguage.value(LanguageCode);
    for (const VoicePreset& Preset : Voices)
    {
        Ui->VoiceListLayout->addWidget(CreateVoiceRow(Preset));
    }

    Ui->VoiceListLayout->addStretch(1);
}

void SettingsWindow::ApplyLogFilters()
{
    if (LogProxyModel == nullptr)
    {
        return;
    }

    const bool bShouldFollowTail = bLogFollowTailEnabled && IsLogScrolledToBottom();
    LogProxyModel->SetLevelFilter(Ui->LogLevelFilterComboBox->currentData().toInt());
    LogProxyModel->SetScopeFilter(Ui->LogScopeFilterComboBox->currentData().toInt());
    LogProxyModel->SetSearchText(Ui->LogSearchLineEdit->text());
    bLogFollowTailEnabled = bShouldFollowTail;
    RequestLogScrollToBottomIfNeeded();
}

void SettingsWindow::CopySelectedLogLines() const
{
    if (LogProxyModel == nullptr || LogModel == nullptr)
    {
        return;
    }

    const QItemSelectionModel* SelectionModel = Ui->LogConsoleListView->selectionModel();
    if (SelectionModel == nullptr)
    {
        return;
    }

    QModelIndexList SelectedRows = SelectionModel->selectedRows();
    if (SelectedRows.isEmpty())
    {
        return;
    }

    std::sort(SelectedRows.begin(), SelectedRows.end(), [](const QModelIndex& Left, const QModelIndex& Right)
    {
        return Left.row() < Right.row();
    });

    QStringList Lines;
    for (const QModelIndex& ProxyIndex : SelectedRows)
    {
        const QModelIndex SourceIndex = LogProxyModel->mapToSource(ProxyIndex);
        const QString     Line        = LogModel->GetPlainText(SourceIndex.row());
        if (!Line.isEmpty())
        {
            Lines.push_back(Line);
        }
    }

    if (!Lines.isEmpty())
    {
        QGuiApplication::clipboard()->setText(Lines.join(QStringLiteral("\n")));
    }
}

bool SettingsWindow::IsLogScrolledToBottom() const
{
    if (Ui == nullptr || Ui->LogConsoleListView == nullptr)
    {
        return true;
    }

    const QScrollBar* VerticalScrollBar = Ui->LogConsoleListView->verticalScrollBar();
    if (VerticalScrollBar == nullptr)
    {
        return true;
    }

    return VerticalScrollBar->value() >= VerticalScrollBar->maximum() - 2;
}

void SettingsWindow::RequestLogScrollToBottomIfNeeded()
{
    if (!bLogFollowTailEnabled || Ui == nullptr || Ui->LogConsoleListView == nullptr)
    {
        return;
    }

    if (bLogAutoScrollPending)
    {
        if (LogAutoScrollTimer != nullptr)
        {
            LogAutoScrollTimer->start();
        }
        return;
    }

    bLogAutoScrollPending = true;

    if (LogAutoScrollTimer != nullptr)
    {
        LogAutoScrollTimer->start();
    }

    QTimer::singleShot(0, this, [this]()
    {
        if (bLogFollowTailEnabled)
        {
            ScrollLogToBottomNow();
        }

        QTimer::singleShot(0, this, [this]()
        {
            if (bLogFollowTailEnabled)
            {
                ScrollLogToBottomNow();
            }
        });
    });
}

void SettingsWindow::CancelLogStickyScroll()
{
    bLogFollowTailEnabled = false;
    bLogAutoScrollPending = false;
    if (LogAutoScrollTimer != nullptr)
    {
        LogAutoScrollTimer->stop();
    }
}

void SettingsWindow::ScrollLogToBottomNow()
{
    if (Ui == nullptr || Ui->LogConsoleListView == nullptr)
    {
        return;
    }

    bIsAutoScrollingLog = true;
    Ui->LogConsoleListView->scrollToBottom();

    QScrollBar* VerticalScrollBar = Ui->LogConsoleListView->verticalScrollBar();
    if (VerticalScrollBar != nullptr)
    {
        VerticalScrollBar->setValue(VerticalScrollBar->maximum());
    }
    bIsAutoScrollingLog = false;
}

void SettingsWindow::ReloadModelLibrary()
{
    const QString PreviousCharacterId = (GetCurrentModelEntry() != nullptr) ? GetCurrentModelEntry()->CharacterId : QString();
    if (!bIsPopulating && Ui->CharacterListWidget->count() > 0)
    {
        CommitCurrentUiToData();
    }

    ModelEntries = ModelRepository.ScanCharacters();
    if (!ModelRepository.GetLastError().isEmpty())
    {
        qWarning() << "Model library reload warning:" << ModelRepository.GetLastError();
    }

    Settings.Characters.clear();
    Settings.Characters.reserve(ModelEntries.size());
    for (const Domain::CharacterLibraryEntry& Entry : ModelEntries)
    {
        Settings.Characters.push_back(ConvertModelEntryToCharacterProfile(Entry));
    }

    CurrentCharacterIndex = Settings.Characters.empty() ? -1 : 0;
    if (!PreviousCharacterId.isEmpty())
    {
        for (int EntryIndex = 0; EntryIndex < static_cast<int>(ModelEntries.size()); ++EntryIndex)
        {
            if (ModelEntries[static_cast<std::size_t>(EntryIndex)].CharacterId == PreviousCharacterId)
            {
                CurrentCharacterIndex = EntryIndex;
                break;
            }
        }
    }

    const CharacterProfile* Character = GetCurrentCharacter();
    CurrentLanguage = Character != nullptr ? FindPreferredLanguageForCharacter(*Character) : QStringLiteral("zh");

    bIsPopulating = true;
    PopulateCharacterList();
    PopulateCharacterDetail(CurrentCharacterIndex);
    bIsPopulating = false;
}

void SettingsWindow::SetActiveNavigationIndex(int PageIndex)
{
    if (PageIndex == ModelsPageIndex && Ui->ContentStackedWidget->currentIndex() != ModelsPageIndex)
    {
        CommitCurrentUiToData();

        const CharacterProfile* Character = GetCurrentCharacter();
        const QString PreferredLanguage = Character != nullptr ? FindPreferredLanguageForCharacter(*Character) : QStringLiteral("zh");

        const bool bWasPopulating = bIsPopulating;
        bIsPopulating = true;

        SetActiveLanguageCode(PreferredLanguage);
        PopulateModelFields(CurrentLanguage);
        PopulateVoiceRows(CurrentLanguage);

        bIsPopulating = bWasPopulating;
    }

    Ui->ContentStackedWidget->setCurrentIndex(PageIndex);
    if (PageIndex == LogPageIndex)
    {
        ApplyLogFilters();
        bLogFollowTailEnabled = true;
        RequestLogScrollToBottomIfNeeded();
    }

    QAbstractButton* CheckedButton = NavigationButtonGroup->button(PageIndex);
    if (CheckedButton != nullptr)
    {
        CheckedButton->setChecked(true);
    }
}

void SettingsWindow::SetActiveLanguageCode(const QString& LanguageCode)
{
    CurrentLanguage = LanguageCode;

    Ui->ZhLanguageButton->setChecked(LanguageCode == QStringLiteral("zh"));
    Ui->EnLanguageButton->setChecked(LanguageCode == QStringLiteral("en"));
    Ui->JaLanguageButton->setChecked(LanguageCode == QStringLiteral("ja"));
}

void SettingsWindow::CommitCurrentUiToData()
{
    Settings = GetSettingsData();
}

void SettingsWindow::CommitCurrentCharacterToData(SettingsData& TargetData) const
{
    if (CurrentCharacterIndex < 0 || CurrentCharacterIndex >= static_cast<int>(TargetData.Characters.size()))
    {
        return;
    }

    CharacterProfile& Character = TargetData.Characters[static_cast<std::size_t>(CurrentCharacterIndex)];
    Character.CharacterName     = Ui->CharacterNameLineEdit->text();
    if (CharacterPersonalityTextEdit != nullptr)
    {
        Character.Personality = CharacterPersonalityTextEdit->toPlainText();
    }

    CommitCurrentModelFieldsToData(TargetData);
    CommitCurrentVoiceRowsToData(TargetData);
}

void SettingsWindow::CommitCurrentModelFieldsToData(SettingsData& TargetData) const
{
    if (CurrentCharacterIndex < 0 || CurrentCharacterIndex >= static_cast<int>(TargetData.Characters.size()))
    {
        return;
    }

    LanguageModelSettings Model;
    Model.PthModelPath  = Ui->PthModelPathLineEdit->property("filePath").toString();
    Model.CkptModelPath = Ui->CkptModelPathLineEdit->property("filePath").toString();
    Model.SynthesisRate = static_cast<double>(Ui->SynthesisRateSlider->value()) / 100.0;
    Model.VoiceRate     = static_cast<double>(Ui->VoiceRateSlider->value()) / 100.0;
    Model.Temperature   = static_cast<double>(Ui->SynthesisTemperatureSlider->value()) / 100.0;

    TargetData.Characters[static_cast<std::size_t>(CurrentCharacterIndex)].ModelsByLanguage[CurrentLanguage] = Model;
}

void SettingsWindow::CommitCurrentVoiceRowsToData(SettingsData& TargetData) const
{
    if (CurrentCharacterIndex < 0 || CurrentCharacterIndex >= static_cast<int>(TargetData.Characters.size()))
    {
        return;
    }

    std::vector<VoicePreset> Voices;
    Voices.reserve(VoiceRows.size());

    for (const VoiceRowWidgets& Row : VoiceRows)
    {
        VoicePreset Preset;
        Preset.ToneName     = Row.ToneLineEdit->text();
        Preset.AudioPath    = Row.AudioPathLineEdit->property("filePath").toString();
        Preset.SubtitleText = Row.SubtitleTextEdit->toPlainText();
        Voices.push_back(Preset);
    }

    TargetData.Characters[static_cast<std::size_t>(CurrentCharacterIndex)].VoicesByLanguage[CurrentLanguage] = Voices;
}

CharacterProfile* SettingsWindow::GetCurrentCharacter()
{
    if (CurrentCharacterIndex < 0 || CurrentCharacterIndex >= static_cast<int>(Settings.Characters.size()))
    {
        return nullptr;
    }

    return &Settings.Characters[static_cast<std::size_t>(CurrentCharacterIndex)];
}

const CharacterProfile* SettingsWindow::GetCurrentCharacter() const
{
    if (CurrentCharacterIndex < 0 || CurrentCharacterIndex >= static_cast<int>(Settings.Characters.size()))
    {
        return nullptr;
    }

    return &Settings.Characters[static_cast<std::size_t>(CurrentCharacterIndex)];
}

LanguageModelSettings* SettingsWindow::GetCurrentLanguageModel()
{
    CharacterProfile* Character = GetCurrentCharacter();
    if (Character == nullptr)
    {
        return nullptr;
    }

    return &Character->ModelsByLanguage[CurrentLanguage];
}

const LanguageModelSettings* SettingsWindow::GetCurrentLanguageModel() const
{
    const CharacterProfile* Character = GetCurrentCharacter();
    if (Character == nullptr)
    {
        return nullptr;
    }

    QMap<QString, LanguageModelSettings>::const_iterator ModelIterator = Character->ModelsByLanguage.constFind(CurrentLanguage);
    if (ModelIterator == Character->ModelsByLanguage.constEnd())
    {
        return nullptr;
    }

    return &ModelIterator.value();
}

void SettingsWindow::AddCharacter()
{
    CommitCurrentUiToData();

    const Domain::CharacterLibraryEntry Entry = BuildPendingCharacterEntry(BuildDefaultCharacterName());

    ModelEntries.push_back(Entry);
    Settings.Characters.push_back(ConvertModelEntryToCharacterProfile(Entry));
    CurrentCharacterIndex = static_cast<int>(Settings.Characters.size()) - 1;
    CurrentLanguage       = QStringLiteral("zh");

    bIsPopulating = true;
    PopulateCharacterList();
    PopulateCharacterDetail(CurrentCharacterIndex);
    bIsPopulating = false;

    Ui->CharacterNameLineEdit->setFocus();
    Ui->CharacterNameLineEdit->selectAll();
    MarkUnsavedChanges();
}

void SettingsWindow::RemoveCurrentCharacter()
{
    if (CurrentCharacterIndex < 0 || CurrentCharacterIndex >= static_cast<int>(Settings.Characters.size()))
    {
        return;
    }

    CommitCurrentUiToData();

    if (CurrentCharacterIndex < static_cast<int>(ModelEntries.size()))
    {
        const QString CharacterId = ModelEntries[static_cast<std::size_t>(CurrentCharacterIndex)].CharacterId;
        if (!bIsPendingCharacterId(CharacterId))
        {
            PendingDeletedCharacterIds.push_back(CharacterId);
        }

        ModelEntries.erase(ModelEntries.begin() + CurrentCharacterIndex);
    }

    Settings.Characters.erase(Settings.Characters.begin() + CurrentCharacterIndex);
    if (Settings.Characters.empty())
    {
        CurrentCharacterIndex = -1;
    }
    else if (CurrentCharacterIndex >= static_cast<int>(Settings.Characters.size()))
    {
        CurrentCharacterIndex = static_cast<int>(Settings.Characters.size()) - 1;
    }

    CurrentLanguage = QStringLiteral("zh");

    bIsPopulating = true;
    PopulateCharacterList();
    PopulateCharacterDetail(CurrentCharacterIndex);
    bIsPopulating = false;
    MarkUnsavedChanges();
}

void SettingsWindow::AddVoicePreset(const QString& AudioPath)
{
    CommitCurrentUiToData();

    CharacterProfile* Character = GetCurrentCharacter();
    if (Character == nullptr)
    {
        return;
    }

    QFileInfo FileInfo(AudioPath);
    VoicePreset Preset;
    Preset.ToneName  = FileInfo.exists() ? FileInfo.completeBaseName() : tr("New tone");
    Preset.AudioPath = AudioPath;

    Character->VoicesByLanguage[CurrentLanguage].push_back(Preset);
    PopulateVoiceRows(CurrentLanguage);
    MarkUnsavedChanges();
}

void SettingsWindow::RemoveVoiceRow(QWidget* RowWidget)
{
    for (std::vector<VoiceRowWidgets>::iterator RowIterator = VoiceRows.begin(); RowIterator != VoiceRows.end(); ++RowIterator)
    {
        if (RowIterator->RowWidget == RowWidget)
        {
            RowWidget->deleteLater();
            VoiceRows.erase(RowIterator);
            CommitCurrentUiToData();
            MarkUnsavedChanges();
            return;
        }
    }
}

void SettingsWindow::ToggleVoiceRow(QWidget* RowWidget)
{
    for (VoiceRowWidgets& Row : VoiceRows)
    {
        if (Row.RowWidget == RowWidget && Row.BodyWidget != nullptr && Row.CollapseButton != nullptr)
        {
            const bool bShouldExpand = !Row.BodyWidget->isVisible();
            Row.BodyWidget->setVisible(bShouldExpand);
            Row.CollapseButton->setText(bShouldExpand ? QStringLiteral("v") : QStringLiteral(">"));
        Row.CollapseButton->setToolTip(bShouldExpand ? tr("Collapse tone") : tr("Expand tone"));
            return;
        }
    }
}

void SettingsWindow::HandleCharacterChanged(int NewCharacterIndex)
{
    if (bIsPopulating || NewCharacterIndex == CurrentCharacterIndex)
    {
        return;
    }

    CommitCurrentUiToData();
    CurrentCharacterIndex = NewCharacterIndex;

    const CharacterProfile* Character = GetCurrentCharacter();
    CurrentLanguage = Character != nullptr ? FindPreferredLanguageForCharacter(*Character) : QStringLiteral("zh");
    PopulateCharacterDetail(CurrentCharacterIndex);
}

void SettingsWindow::HandleCharacterNameChanged(const QString& NewName)
{
    if (bIsPopulating || CurrentCharacterIndex < 0 || CurrentCharacterIndex >= Ui->CharacterListWidget->count())
    {
        return;
    }

    CharacterProfile* Character = GetCurrentCharacter();
    if (Character == nullptr)
    {
        return;
    }

    Character->CharacterName = NewName;
    MarkUnsavedChanges();

    const QString FallbackName = tr("Character %1").arg(CurrentCharacterIndex + 1);
    QListWidgetItem* Item      = Ui->CharacterListWidget->item(CurrentCharacterIndex);
    if (Item != nullptr)
    {
        Item->setText(NormalizeDisplayName(NewName, FallbackName));
    }
}

void SettingsWindow::HandleLanguageChanged(const QString& NewLanguageCode)
{
    if (bIsPopulating || NewLanguageCode == CurrentLanguage)
    {
        return;
    }

    CommitCurrentUiToData();

    const bool bWasPopulating = bIsPopulating;
    bIsPopulating = true;

    SetActiveLanguageCode(NewLanguageCode);
    PopulateModelFields(CurrentLanguage);
    PopulateVoiceRows(CurrentLanguage);

    bIsPopulating = bWasPopulating;
}

void SettingsWindow::HandleSaveClicked()
{
    if (bIsRecordingHotkey)
    {
        CancelHotkeyRecording();
    }

    SaveAllChanges();
}

void SettingsWindow::HandleCancelClicked()
{
    if (bIsRecordingHotkey)
    {
        CancelHotkeyRecording();
        return;
    }

    if (ConfirmCloseWithUnsavedChanges())
    {
        if (!bCloseSavedDuringPrompt)
        {
            emit SettingsCancelled();
        }
        bIsClosingAccepted = true;
        close();
    }
}

void SettingsWindow::BeginHotkeyRecording()
{
    if (bIsRecordingHotkey)
    {
        CancelHotkeyRecording();
        return;
    }

    HotkeyBeforeRecording = Ui->HotkeyButton->text();
    bIsRecordingHotkey       = true;
    HotkeyRecordingModifiers = Qt::NoModifier;
    Ui->HotkeyButton->setText(tr("Press a hotkey... Esc to cancel"));
    Ui->HotkeyButton->setFocus(Qt::OtherFocusReason);
    Ui->HotkeyButton->grabKeyboard();
    SetHotkeyRecordingVisualState(true);
}

void SettingsWindow::FinishHotkeyRecording(const QString& HotkeyText)
{
    if (!bIsRecordingHotkey)
    {
        return;
    }

    bIsRecordingHotkey       = false;
    HotkeyRecordingModifiers = Qt::NoModifier;
    Ui->HotkeyButton->releaseKeyboard();
    Ui->HotkeyButton->setText(HotkeyText);
    SetHotkeyRecordingVisualState(false);
    MarkUnsavedChanges();
}

void SettingsWindow::CancelHotkeyRecording()
{
    if (!bIsRecordingHotkey)
    {
        return;
    }

    bIsRecordingHotkey       = false;
    HotkeyRecordingModifiers = Qt::NoModifier;
    Ui->HotkeyButton->releaseKeyboard();
    Ui->HotkeyButton->setText(HotkeyBeforeRecording);
    SetHotkeyRecordingVisualState(false);
}

void SettingsWindow::HandleDroppedFiles(const QList<QUrl>& Urls)
{
    for (const QUrl& Url : Urls)
    {
        if (Url.isLocalFile())
        {
            ApplyDroppedFilePath(Url.toLocalFile());
        }
    }
}

void SettingsWindow::ApplyDroppedFilePath(const QString& FilePath)
{
    if (FilePath.isEmpty())
    {
        return;
    }

    if (bIsAudioFile(FilePath))
    {
        AddVoicePreset(FilePath);
        qDebug() << "Audio file staged into model library:" << FilePath;
        return;
    }

    const QString Suffix = QFileInfo(FilePath).suffix().toLower();
    if (Suffix == QStringLiteral("ckpt") || Suffix == QStringLiteral("pth"))
    {
        QWidget* TargetWidget = Suffix == QStringLiteral("ckpt") ? Ui->CkptModelPathLineEdit : Ui->PthModelPathLineEdit;
        SetDropFieldFileValue(TargetWidget, FilePath);
        qDebug() << "Model file staged into model library:" << FilePath;
        return;
    }

    qWarning() << "Unsupported dropped file for model detail:" << FilePath;
}

void SettingsWindow::BrowseGptSovitsLaunchScript()
{
    const QString FilePath = QFileDialog::getOpenFileName(
        this,
        tr("Select GPT-SoVITS launch script"),
        QString(),
        tr("Windows launch scripts (*.bat *.cmd)"));
    if (FilePath.isEmpty())
    {
        return;
    }

    const QString Suffix = QFileInfo(FilePath).suffix().toLower();
    if (Suffix != QStringLiteral("bat") && Suffix != QStringLiteral("cmd"))
    {
        qWarning() << "Selected GPT-SoVITS launch script type mismatch:" << FilePath;
        return;
    }

    Ui->GptSovitsLaunchScriptLineEdit->setText(QDir::toNativeSeparators(FilePath));
}

void SettingsWindow::BrowseAndImportModelFile(const QString& FileType)
{
    const QString NormalizedType = FileType.toLower();
    const QString Filter = NormalizedType == QStringLiteral("ckpt")
        ? tr("GPT models (*.ckpt)")
        : tr("SoVITS models (*.pth)");

    const QString FilePath = QFileDialog::getOpenFileName(this, tr("Select model file"), QString(), Filter);
    if (FilePath.isEmpty())
    {
        return;
    }

    if (QFileInfo(FilePath).suffix().toLower() != NormalizedType)
    {
        qWarning() << "Selected model file type mismatch:" << FilePath;
        return;
    }

    ApplyDroppedFilePath(FilePath);
}

void SettingsWindow::BrowseAndImportVoiceFile(QWidget* RowWidget)
{
    const QString FilePath = QFileDialog::getOpenFileName(this, tr("Select audio file"), QString(), tr("Audio files (*.wav *.mp3)"));
    if (FilePath.isEmpty())
    {
        return;
    }

    ImportVoiceFileForRow(RowWidget, FilePath);
}

void SettingsWindow::ImportVoiceFileForRow(QWidget* RowWidget, const QString& FilePath)
{
    if (!bIsAudioFile(FilePath))
    {
        qWarning() << "Selected voice file type mismatch:" << FilePath;
        return;
    }

    int ToneIndex = -1;
    for (int RowIndex = 0; RowIndex < static_cast<int>(VoiceRows.size()); ++RowIndex)
    {
        if (VoiceRows[static_cast<std::size_t>(RowIndex)].RowWidget == RowWidget)
        {
            ToneIndex = RowIndex;
            break;
        }
    }

    CharacterProfile* Character = GetCurrentCharacter();
    if (Character == nullptr || ToneIndex < 0)
    {
        qWarning() << "Voice file import ignored because no voice row is selected:" << FilePath;
        return;
    }

    std::vector<VoicePreset>& Voices = Character->VoicesByLanguage[CurrentLanguage];
    if (ToneIndex < static_cast<int>(Voices.size()))
    {
        Voices[static_cast<std::size_t>(ToneIndex)].AudioPath = FilePath;
    }

    PopulateVoiceRows(CurrentLanguage);
    MarkUnsavedChanges();
}

void SettingsWindow::ShowDropFieldContextMenu(QWidget* TargetWidget, const QPoint& LocalPosition)
{
    if (TargetWidget == nullptr)
    {
        return;
    }

    QMenu Menu(this);
    const bool bIsVoiceField = GetVoiceRowForAudioField(TargetWidget) != nullptr;
    QAction* OpenLocationAction = Menu.addAction(bIsVoiceField ? tr("Open audio file location") : tr("Open model location"));
    Menu.addSeparator();
    QAction* ClearAction = Menu.addAction(tr("Clear field"));
    QAction* DeleteAction = Menu.addAction(tr("Delete file and clear field"));

    const bool bHasFile = !GetDropFieldFileName(TargetWidget).isEmpty();
    OpenLocationAction->setEnabled(!GetDropFieldLocationPath(TargetWidget).isEmpty());
    ClearAction->setEnabled(bHasFile);
    DeleteAction->setEnabled(bHasFile);

    const QAction* SelectedAction = Menu.exec(TargetWidget->mapToGlobal(LocalPosition));
    if (SelectedAction == OpenLocationAction)
    {
        OpenDropFieldLocation(TargetWidget);
    }
    else if (SelectedAction == ClearAction)
    {
        ClearDropField(TargetWidget, false);
    }
    else if (SelectedAction == DeleteAction)
    {
        ClearDropField(TargetWidget, true);
    }
}

void SettingsWindow::ClearDropField(QWidget* TargetWidget, bool bShouldDeleteFile)
{
    if (TargetWidget == nullptr)
    {
        return;
    }

    CommitCurrentUiToData();
    const QString FilePath = GetDropFieldFilePath(TargetWidget);

    if (bShouldDeleteFile && !FilePath.isEmpty())
    {
        PendingDeletedFilePaths.push_back(FilePath);
    }

    CharacterProfile* Character = GetCurrentCharacter();
    if (Character == nullptr)
    {
        return;
    }

    if (TargetWidget == Ui->PthModelPathLineEdit)
    {
        Character->ModelsByLanguage[CurrentLanguage].PthModelPath.clear();
        Ui->PthModelPathLineEdit->setProperty("filePath", QString());
        Ui->PthModelPathLineEdit->clear();
    }
    else if (TargetWidget == Ui->CkptModelPathLineEdit)
    {
        Character->ModelsByLanguage[CurrentLanguage].CkptModelPath.clear();
        Ui->CkptModelPathLineEdit->setProperty("filePath", QString());
        Ui->CkptModelPathLineEdit->clear();
    }
    else
    {
        const int RowIndex = GetVoiceRowIndexForAudioField(TargetWidget);
        std::vector<VoicePreset>& Voices = Character->VoicesByLanguage[CurrentLanguage];
        if (RowIndex >= 0 && RowIndex < static_cast<int>(Voices.size()))
        {
            Voices[static_cast<std::size_t>(RowIndex)].AudioPath.clear();
        }

        QLineEdit* AudioLineEdit = qobject_cast<QLineEdit*>(TargetWidget);
        if (AudioLineEdit != nullptr)
        {
            AudioLineEdit->setProperty("filePath", QString());
            AudioLineEdit->clear();
        }
    }

    MarkUnsavedChanges();
}

void SettingsWindow::OpenDropFieldLocation(QWidget* TargetWidget) const
{
    const QString LocationPath = GetDropFieldLocationPath(TargetWidget);
    if (LocationPath.isEmpty())
    {
        return;
    }

    QDesktopServices::openUrl(QUrl::fromLocalFile(LocationPath));
}

bool SettingsWindow::SaveAllChanges()
{
    CommitCurrentUiToData();
    if (!SaveModelLibraryMetadata())
    {
        return false;
    }

    const bool bInterfaceLanguageChanged =
        Settings.General.InterfaceLanguage != BaselineSettings.General.InterfaceLanguage;
    bHasUnsavedChanges = false;
    UpdateSaveButtonState();
    qDebug() << "Settings saved. Character count:" << Settings.Characters.size();
    BaselineSettings = Settings;
    BaselineModelEntries = ModelEntries;
    emit SettingsSaved(Settings);
    if (bInterfaceLanguageChanged)
    {
        PromptForRestartAfterInterfaceLanguageChange();
    }
    return true;
}

void SettingsWindow::PromptForRestartAfterInterfaceLanguageChange()
{
    QMessageBox Dialog(this);
    Dialog.setIcon(QMessageBox::Information);
    Dialog.setWindowTitle(tr("Interface language changed"));
    Dialog.setText(tr("The interface language will be applied after restarting MaidWhisper."));
    QPushButton* RestartButton = Dialog.addButton(tr("Restart now"), QMessageBox::AcceptRole);
    Dialog.addButton(tr("Later"), QMessageBox::RejectRole);
    Dialog.exec();

    if (Dialog.clickedButton() == RestartButton)
    {
        emit RestartRequested();
    }
}

void SettingsWindow::BeginReleaseUpdateCheck()
{
    if (ActiveReleaseUpdateRequestId != 0)
    {
        return;
    }

    Ui->CheckUpdateButton->setEnabled(false);
    Ui->CheckUpdateButton->setText(tr("Checking for updates..."));
    SetReleaseUpdateStatus(tr("Checking for updates..."), QStringLiteral("loading"));
    ActiveReleaseUpdateRequestId =
        ReleaseUpdateChecker.CheckLatestRelease(QCoreApplication::applicationVersion());
}

void SettingsWindow::HandleReleaseUpdateCheckCompleted(const Services::GitHubReleaseUpdateResult& Result)
{
    if (Result.RequestId != ActiveReleaseUpdateRequestId)
    {
        return;
    }

    ActiveReleaseUpdateRequestId = 0;
    Ui->CheckUpdateButton->setEnabled(true);
    Ui->CheckUpdateButton->setText(tr("Check for updates"));

    if (Result.Status == Services::GitHubReleaseUpdateStatus::Failed)
    {
        SetReleaseUpdateStatus(
            tr("Unable to check for updates: %1").arg(Result.Message),
            QStringLiteral("error"));
        return;
    }

    if (Result.Status == Services::GitHubReleaseUpdateStatus::UpToDate)
    {
        SetReleaseUpdateStatus(
            tr("You are using the latest version: %1.").arg(Result.CurrentVersion),
            QStringLiteral("ready"));
        return;
    }

    const QString Message = tr("MaidWhisper %1 is available. You are using %2.")
        .arg(Result.LatestVersion, Result.CurrentVersion);
    SetReleaseUpdateStatus(Message, QStringLiteral("warning"));

    QMessageBox Dialog(this);
    Dialog.setIcon(QMessageBox::Information);
    Dialog.setWindowTitle(tr("Update available"));
    Dialog.setText(Message);
    QPushButton* OpenReleasePageButton = Dialog.addButton(tr("Open releases page"), QMessageBox::AcceptRole);
    Dialog.addButton(tr("Later"), QMessageBox::RejectRole);
    Dialog.setStyleSheet(styleSheet());
    Dialog.setDefaultButton(OpenReleasePageButton);
    Dialog.exec();

    if (Dialog.clickedButton() == OpenReleasePageButton)
    {
        QDesktopServices::openUrl(QUrl(Result.ReleasePageUrl));
    }
}

void SettingsWindow::SetReleaseUpdateStatus(const QString& Message, const QString& State)
{
    Ui->UpdateStatusLabel->setText(Message);
    Ui->UpdateStatusLabel->setVisible(!Message.isEmpty());
    Ui->UpdateStatusLabel->setProperty("statusState", State);
    Ui->UpdateStatusLabel->style()->unpolish(Ui->UpdateStatusLabel);
    Ui->UpdateStatusLabel->style()->polish(Ui->UpdateStatusLabel);
}

bool SettingsWindow::SaveModelLibraryMetadata()
{
    for (int CharacterIndex = 0; CharacterIndex < static_cast<int>(Settings.Characters.size()) && CharacterIndex < static_cast<int>(ModelEntries.size()); ++CharacterIndex)
    {
        if (!bPrepareCharacterEntryForSave(CharacterIndex))
        {
            return false;
        }

        if (!bImportPendingFilesForSave(CharacterIndex))
        {
            return false;
        }

        Domain::CharacterLibraryEntry& Entry = ModelEntries[static_cast<std::size_t>(CharacterIndex)];
        Entry.Metadata = ConvertCharacterProfileToMetadata(Settings.Characters[static_cast<std::size_t>(CharacterIndex)], Entry.Metadata);
        Entry.DisplayName = Entry.Metadata.DisplayName;

        if (!ModelRepository.SaveMetadata(Entry.Metadata))
        {
            qWarning() << "Model metadata save failed:" << Entry.CharacterId << ModelRepository.GetLastError();
            return false;
        }
    }

    for (const QString& FilePath : PendingDeletedFilePaths)
    {
        if (!FilePath.isEmpty() && QFileInfo(FilePath).exists() && !QFile::remove(FilePath))
        {
            qWarning() << "Failed to delete model library file:" << FilePath;
            return false;
        }
    }

    for (const QString& CharacterId : PendingDeletedCharacterIds)
    {
        if (!ModelRepository.DeleteCharacter(CharacterId))
        {
            qWarning() << "Failed to remove model character:" << ModelRepository.GetLastError();
            return false;
        }
    }

    PendingDeletedFilePaths.clear();
    PendingDeletedCharacterIds.clear();
    return true;
}

bool SettingsWindow::ConfirmCloseWithUnsavedChanges()
{
    bCloseSavedDuringPrompt = false;
    if (!bHasUnsavedChanges)
    {
        return true;
    }

    QMessageBox Dialog(this);
    Dialog.setWindowTitle(tr("Unsaved settings"));
    Dialog.setText(tr("Settings have not been saved. Save before closing?"));
    Dialog.setIcon(QMessageBox::Warning);

    QPushButton* SaveButton = Dialog.addButton(tr("Save"), QMessageBox::AcceptRole);
    SaveButton->setObjectName(QStringLiteral("DialogPrimaryButton"));
    QPushButton* DiscardButton = Dialog.addButton(tr("Discard"), QMessageBox::DestructiveRole);
    QPushButton* CancelButton = Dialog.addButton(tr("Cancel"), QMessageBox::RejectRole);
    Dialog.setStyleSheet(styleSheet());
    Dialog.setDefaultButton(SaveButton);
    Dialog.exec();

    if (Dialog.clickedButton() == SaveButton)
    {
        const bool bDidSave = SaveAllChanges();
        bCloseSavedDuringPrompt = bDidSave;
        return bDidSave;
    }

    if (Dialog.clickedButton() == DiscardButton)
    {
        ResetDraftToBaseline();
        return true;
    }

    Q_UNUSED(CancelButton);
    return false;
}

void SettingsWindow::MarkUnsavedChanges()
{
    if (!bIsPopulating)
    {
        bHasUnsavedChanges = true;
        UpdateSaveButtonState();
    }
}

void SettingsWindow::UpdateSaveButtonState()
{
    if (Ui != nullptr && Ui->SaveButton != nullptr)
    {
        Ui->SaveButton->setEnabled(bHasUnsavedChanges);
    }
}

void SettingsWindow::UpdateBackendHealthControls()
{
    if (BackendHealthStatusLabel == nullptr || BackendHealthCheckButton == nullptr || Ui == nullptr)
    {
        return;
    }

    const bool bIsHttpMode = Ui->TtsBackendModeComboBox->currentData().toString() == QStringLiteral("http");
    BackendHealthCheckButton->setEnabled(bIsHttpMode && BackendHealthStatusLabel->property("statusLevel").toString() != QStringLiteral("loading"));

    if (!bIsHttpMode)
    {
        BackendHealthStatusLabel->setText(tr("Mock diagnostics does not use the HTTP backend"));
        ApplyBackendHealthStatusStyle(QStringLiteral("unknown"));
    }
}

void SettingsWindow::UpdateGptSovitsLifecycleControls()
{
    Ui->GptSovitsIdleTimeoutMinutesComboBox->setEnabled(
        Ui->ReleaseGptSovitsWhenIdleCheckBox->isChecked());
    Ui->GptSovitsIdleTimeoutFieldLabel->setEnabled(
        Ui->ReleaseGptSovitsWhenIdleCheckBox->isChecked());
    Ui->GptSovitsIdleTimeoutUnitLabel->setEnabled(
        Ui->ReleaseGptSovitsWhenIdleCheckBox->isChecked());
}

void SettingsWindow::ApplyBackendHealthStatusStyle(const QString& StatusLevel)
{
    if (BackendHealthStatusLabel == nullptr)
    {
        return;
    }

    BackendHealthStatusLabel->setProperty("statusLevel", StatusLevel);
    BackendHealthStatusLabel->style()->unpolish(BackendHealthStatusLabel);
    BackendHealthStatusLabel->style()->polish(BackendHealthStatusLabel);
    BackendHealthStatusLabel->update();
}

void SettingsWindow::PopulateAiPromptComboBox()
{
    if (AiSystemPromptComboBox == nullptr)
    {
        return;
    }

    AiSystemPromptComboBox->clear();
    const std::vector<Services::PromptTemplate> Templates = Services::PromptRepository::LoadPromptTemplates();
    for (const Services::PromptTemplate& Template : Templates)
    {
        const QString Label = Template.Version.isEmpty()
            ? Template.Title
            : QStringLiteral("%1 (%2)").arg(Template.Title, Template.Version);
        AiSystemPromptComboBox->addItem(Label, Template.Id);
    }

    if (AiSystemPromptComboBox->count() == 0)
    {
        AiSystemPromptComboBox->addItem(QStringLiteral("Reading text optimize"), QStringLiteral("reading_text_optimize"));
    }
}

void SettingsWindow::PopulateLlmProviderComboBox()
{
    if (LlmProviderComboBox == nullptr)
    {
        return;
    }

    LlmProviderComboBox->clear();
    const std::vector<Services::LlmProviderPreset> Presets = Services::LlmProviderRepository::LoadProviderPresets();
    for (const Services::LlmProviderPreset& Preset : Presets)
    {
        LlmProviderComboBox->addItem(Preset.Label, Preset.Id);
        const int ItemIndex = LlmProviderComboBox->count() - 1;
        LlmProviderComboBox->setItemData(ItemIndex, Preset.EndpointUrl, LlmProviderEndpointUrlRole);
        LlmProviderComboBox->setItemData(ItemIndex, Preset.Models, LlmProviderModelsRole);
        LlmProviderComboBox->setItemData(ItemIndex, Preset.DefaultModel, LlmProviderDefaultModelRole);
        LlmProviderComboBox->setItemData(ItemIndex, Preset.ModelsEndpointPath, LlmProviderModelsEndpointPathRole);
    }
}

void SettingsWindow::ApplySelectedLlmProviderPreset()
{
    if (LlmProviderComboBox == nullptr || LlmModelComboBox == nullptr)
    {
        return;
    }

    const int CurrentIndex = LlmProviderComboBox->currentIndex();
    const QString EndpointUrl = LlmProviderComboBox->itemData(CurrentIndex, LlmProviderEndpointUrlRole).toString();
    const QStringList Models = LlmProviderComboBox->itemData(CurrentIndex, LlmProviderModelsRole).toStringList();
    const QString DefaultModel = LlmProviderComboBox->itemData(CurrentIndex, LlmProviderDefaultModelRole).toString();
    const QString PreviousModel = LlmModelComboBox->currentText();

    if (!bIsPopulating)
    {
        if (LlmEndpointLineEdit != nullptr)
        {
            LlmEndpointLineEdit->setText(EndpointUrl);
        }
        PopulateLlmModelOptions(Models, DefaultModel);
        ScheduleLlmModelDiscovery();
        return;
    }

    PopulateLlmModelOptions(Models, PreviousModel.isEmpty() ? DefaultModel : PreviousModel);
}

void SettingsWindow::ScheduleLlmModelDiscovery()
{
    ActiveLlmModelDiscoveryRequestId = 0;
    LlmProviderRepository.CancelAllDiscoveries();
    if (LlmModelDiscoveryRefreshButton != nullptr)
    {
        LlmModelDiscoveryRefreshButton->setEnabled(true);
    }
    if (LlmModelDiscoveryDebounceTimer != nullptr)
    {
        LlmModelDiscoveryDebounceTimer->start();
    }
}

void SettingsWindow::RequestLlmModelDiscovery()
{
    if (LlmProviderComboBox == nullptr || LlmEndpointLineEdit == nullptr || LlmApiKeyLineEdit == nullptr)
    {
        return;
    }

    if (LlmModelDiscoveryDebounceTimer != nullptr)
    {
        LlmModelDiscoveryDebounceTimer->stop();
    }

    ActiveLlmModelDiscoveryRequestId = 0;
    LlmProviderRepository.CancelAllDiscoveries();

    const QString EndpointUrl = LlmEndpointLineEdit->text().trimmed();
    if (EndpointUrl.isEmpty())
    {
        SetLlmModelDiscoveryStatus(tr("Enter an endpoint to fetch the model list automatically."), QStringLiteral("idle"));
        if (LlmModelDiscoveryRefreshButton != nullptr)
        {
            LlmModelDiscoveryRefreshButton->setEnabled(true);
        }
        return;
    }

    const int CurrentIndex = LlmProviderComboBox->currentIndex();
    const QString ProviderId = LlmProviderComboBox->currentData().toString();
    const QString ModelsEndpointPath = LlmProviderComboBox
        ->itemData(CurrentIndex, LlmProviderModelsEndpointPathRole)
        .toString();

    SetLlmModelDiscoveryStatus(tr("Fetching model list..."), QStringLiteral("loading"));
    if (LlmModelDiscoveryRefreshButton != nullptr)
    {
        LlmModelDiscoveryRefreshButton->setEnabled(false);
    }
    ActiveLlmModelDiscoveryRequestId = LlmProviderRepository.DiscoverModels(
        ProviderId,
        EndpointUrl,
        ModelsEndpointPath,
        LlmApiKeyLineEdit->text());
}

void SettingsWindow::HandleLlmModelDiscoveryCompleted(const Services::LlmProviderModelDiscoveryResult& Result)
{
    if (Result.RequestId != ActiveLlmModelDiscoveryRequestId)
    {
        return;
    }

    ActiveLlmModelDiscoveryRequestId = 0;
    if (LlmModelDiscoveryRefreshButton != nullptr)
    {
        LlmModelDiscoveryRefreshButton->setEnabled(true);
    }

    if (!Result.bSucceeded)
    {
        SetLlmModelDiscoveryStatus(
            tr("Unable to update the model list. Existing options were preserved: %1").arg(Result.Message),
            QStringLiteral("error"));
        return;
    }

    QStringList Models = LlmProviderComboBox
        ->itemData(LlmProviderComboBox->currentIndex(), LlmProviderModelsRole)
        .toStringList();
    Models.append(Result.Models);
    Models.removeDuplicates();
    PopulateLlmModelOptions(Models, LlmModelComboBox->currentText());
    SetLlmModelDiscoveryStatus(
        tr("Fetched %1 models.").arg(Result.Models.size()),
        QStringLiteral("success"));
}

void SettingsWindow::PopulateLlmModelOptions(const QStringList& Models, const QString& PreferredModel)
{
    if (LlmModelComboBox == nullptr)
    {
        return;
    }

    QStringList NormalizedModels;
    for (const QString& Model : Models)
    {
        const QString NormalizedModel = Model.trimmed();
        if (!NormalizedModel.isEmpty())
        {
            NormalizedModels.push_back(NormalizedModel);
        }
    }
    NormalizedModels.removeDuplicates();

    const bool bWasBlocked = LlmModelComboBox->blockSignals(true);
    LlmModelComboBox->clear();
    LlmModelComboBox->addItems(NormalizedModels);
    LlmModelComboBox->setCurrentText(PreferredModel.trimmed());
    LlmModelComboBox->blockSignals(bWasBlocked);
}

void SettingsWindow::SetLlmModelDiscoveryStatus(const QString& Message, const QString& State)
{
    if (LlmModelDiscoveryStatusLabel == nullptr)
    {
        return;
    }

    LlmModelDiscoveryStatusLabel->setText(Message);
    LlmModelDiscoveryStatusLabel->setProperty("discoveryState", State);
    LlmModelDiscoveryStatusLabel->style()->unpolish(LlmModelDiscoveryStatusLabel);
    LlmModelDiscoveryStatusLabel->style()->polish(LlmModelDiscoveryStatusLabel);
}

void SettingsWindow::UpdatePersonaCreativityLabel()
{
    if (AiPersonaCreativitySlider == nullptr)
    {
        return;
    }

    const Services::PersonaCreativityLevel CreativityLevel =
        Services::PersonaCreativityRepository::ResolveLevel(AiPersonaCreativitySlider->value());
    if (AiPersonaCreativityValueLabel != nullptr)
    {
        AiPersonaCreativityValueLabel->setText(tr(qPrintable(CreativityLevel.Label)));
    }
    if (AiPersonaCreativityDescriptionLabel != nullptr)
    {
        AiPersonaCreativityDescriptionLabel->setText(tr(qPrintable(CreativityLevel.Description)));
    }
}

void SettingsWindow::UpdateAiOptimizeControls()
{
    if (AiPersonaEnabledCheckBox == nullptr)
    {
        return;
    }

    const bool bPersonaEnabled = AiPersonaEnabledCheckBox->isChecked();
    if (AiPersonaFieldsFrame != nullptr)
    {
        AiPersonaFieldsFrame->setEnabled(bPersonaEnabled);
    }
    if (CharacterPersonalityFieldLabel != nullptr)
    {
        CharacterPersonalityFieldLabel->setVisible(bPersonaEnabled);
    }
    if (CharacterPersonalityTextEdit != nullptr)
    {
        CharacterPersonalityTextEdit->setVisible(bPersonaEnabled);
    }

    const bool bTranslationEnabled = AiTranslationEnabledCheckBox != nullptr && AiTranslationEnabledCheckBox->isChecked();
    if (AiTranslationFieldsFrame != nullptr)
    {
        AiTranslationFieldsFrame->setEnabled(bTranslationEnabled);
    }
    if (AiChinesePreferenceComboBox != nullptr)
    {
        AiChinesePreferenceComboBox->setEnabled(bTranslationEnabled);
    }
}

void SettingsWindow::ResetDraftToBaseline()
{
    Settings              = BaselineSettings;
    ModelEntries          = BaselineModelEntries;
    CurrentCharacterIndex = Settings.Characters.empty() ? -1 : 0;
    CurrentLanguage       = QStringLiteral("zh");
    PendingDeletedCharacterIds.clear();
    PendingDeletedFilePaths.clear();
    ClearDropHoverState();

    const bool bWasPopulating = bIsPopulating;
    bIsPopulating = true;

    PopulateCharacterList();
    PopulateCharacterDetail(CurrentCharacterIndex);
    PopulateAllFields();

    bIsPopulating = bWasPopulating;

    bHasUnsavedChanges = false;
    UpdateSaveButtonState();
}

QWidget* SettingsWindow::CreateVoiceRow(const VoicePreset& Preset)
{
    QFrame* RowFrame = new QFrame(Ui->VoiceScrollContent);
    RowFrame->setObjectName(QStringLiteral("VoiceRowFrame"));

    QVBoxLayout* RowLayout = new QVBoxLayout(RowFrame);
    RowLayout->setContentsMargins(12, 12, 12, 12);
    RowLayout->setSpacing(8);

    QHBoxLayout* HeaderLayout = new QHBoxLayout();
    HeaderLayout->setContentsMargins(0, 0, 0, 0);
    HeaderLayout->setSpacing(8);

    QToolButton* CollapseButton = new QToolButton(RowFrame);
    CollapseButton->setObjectName(QStringLiteral("VoiceCollapseButton"));
    CollapseButton->setText(QStringLiteral(">"));
    CollapseButton->setToolTip(tr("Expand tone"));
    CollapseButton->setFixedSize(28, 28);

    QLineEdit* ToneLineEdit = new QLineEdit(RowFrame);
    ToneLineEdit->setObjectName(QStringLiteral("VoiceToneLineEdit"));
    ToneLineEdit->setPlaceholderText(tr("Tone name"));
    ToneLineEdit->setText(Preset.ToneName);

    QLineEdit* AudioPathLineEdit = new QLineEdit(RowFrame);
    AudioPathLineEdit->setObjectName(QStringLiteral("VoiceAudioPathLineEdit"));
    AudioPathLineEdit->setReadOnly(true);
    AudioPathLineEdit->setProperty("filePath", Preset.AudioPath);
    AudioPathLineEdit->setAcceptDrops(true);
    AudioPathLineEdit->setContextMenuPolicy(Qt::CustomContextMenu);
    AudioPathLineEdit->installEventFilter(this);
    AudioPathLineEdit->setPlaceholderText(tr("Drag a .wav / .mp3 audio file into the settings area"));
    AudioPathLineEdit->setText(QFileInfo(Preset.AudioPath).fileName());

    QToolButton* BrowseAudioButton = new QToolButton(RowFrame);
    BrowseAudioButton->setObjectName(QStringLiteral("BrowseAudioButton"));
    BrowseAudioButton->setIcon(QIcon(QStringLiteral(":/icons/folder.svg")));
    BrowseAudioButton->setIconSize(QSize(22, 22));
    BrowseAudioButton->setToolTip(tr("Select audio file"));
    BrowseAudioButton->setFixedSize(38, 38);
    connect(BrowseAudioButton, &QToolButton::clicked, this, [this, RowFrame]()
    {
        BrowseAndImportVoiceFile(RowFrame);
    });
    connect(AudioPathLineEdit, &QLineEdit::customContextMenuRequested, this, [this, AudioPathLineEdit](const QPoint& Position)
    {
        ShowDropFieldContextMenu(AudioPathLineEdit, Position);
    });
    connect(ToneLineEdit, &QLineEdit::textChanged, this, &SettingsWindow::MarkUnsavedChanges);

    QToolButton* DeleteVoiceButton = new QToolButton(RowFrame);
    DeleteVoiceButton->setObjectName(QStringLiteral("DeleteVoiceButton"));
    DeleteVoiceButton->setIcon(QIcon(QStringLiteral(":/icons/close.svg")));
    DeleteVoiceButton->setIconSize(QSize(22, 22));
    DeleteVoiceButton->setToolTip(tr("Delete tone"));
    DeleteVoiceButton->setFixedSize(38, 38);

    HeaderLayout->addWidget(CollapseButton);
    HeaderLayout->addWidget(ToneLineEdit, 1);
    HeaderLayout->addWidget(AudioPathLineEdit, 3);
    HeaderLayout->addWidget(BrowseAudioButton);
    HeaderLayout->addWidget(DeleteVoiceButton);

    QWidget* BodyWidget = new QWidget(RowFrame);
    BodyWidget->setObjectName(QStringLiteral("VoiceBodyWidget"));
    BodyWidget->setVisible(false);
    QVBoxLayout* BodyLayout = new QVBoxLayout(BodyWidget);
    BodyLayout->setContentsMargins(36, 0, 0, 0);
    BodyLayout->setSpacing(0);

    QTextEdit* SubtitleTextEdit = new QTextEdit(BodyWidget);
    SubtitleTextEdit->setObjectName(QStringLiteral("VoiceSubtitleTextEdit"));
    SubtitleTextEdit->setPlaceholderText(tr("Audio content / subtitle text"));
    SubtitleTextEdit->setPlainText(Preset.SubtitleText);
    SubtitleTextEdit->setMinimumHeight(78);
    connect(SubtitleTextEdit, &QTextEdit::textChanged, this, &SettingsWindow::MarkUnsavedChanges);

    BodyLayout->addWidget(SubtitleTextEdit);

    connect(CollapseButton, &QToolButton::clicked, this, [this, RowFrame]()
    {
        ToggleVoiceRow(RowFrame);
    });
    connect(DeleteVoiceButton, &QToolButton::clicked, this, [this, RowFrame]()
    {
        RemoveVoiceRow(RowFrame);
    });

    RowLayout->addLayout(HeaderLayout);
    RowLayout->addWidget(BodyWidget);

    VoiceRowWidgets Row;
    Row.RowWidget         = RowFrame;
    Row.BodyWidget        = BodyWidget;
    Row.CollapseButton    = CollapseButton;
    Row.ToneLineEdit      = ToneLineEdit;
    Row.AudioPathLineEdit = AudioPathLineEdit;
    Row.SubtitleTextEdit  = SubtitleTextEdit;
    VoiceRows.push_back(Row);

    return RowFrame;
}

QString SettingsWindow::BuildDefaultCharacterName() const
{
    return tr("Empty character %1").arg(Settings.Characters.size() + 1);
}

QString SettingsWindow::BuildPendingCharacterId() const
{
    return QStringLiteral("__pending_character_%1").arg(ModelEntries.size() + 1);
}

QString SettingsWindow::FindPreferredLanguageForCharacter(const CharacterProfile& Character) const
{
    for (const QString& LanguageCode : Services::ModelLibraryRepository::GetSupportedLanguageCodes())
    {
        const std::vector<VoicePreset> Voices = Character.VoicesByLanguage.value(LanguageCode);
        if (!Voices.empty())
        {
            return LanguageCode;
        }
    }

    return QStringLiteral("zh");
}

Domain::CharacterLibraryEntry SettingsWindow::BuildPendingCharacterEntry(const QString& DisplayName) const
{
    Domain::CharacterModelMetadata Metadata;
    Metadata.SchemaVersion = 1;
    Metadata.CharacterId   = BuildPendingCharacterId();
    Metadata.DisplayName   = DisplayName;

    for (const QString& LanguageCode : Services::ModelLibraryRepository::GetSupportedLanguageCodes())
    {
        Metadata.Languages.insert(LanguageCode, Domain::LanguageModelMetadata {});
    }

    Domain::CharacterLibraryEntry Entry;
    Entry.CharacterId = Metadata.CharacterId;
    Entry.DisplayName = Metadata.DisplayName;
    Entry.Metadata    = Metadata;
    return Entry;
}

CharacterProfile SettingsWindow::ConvertModelEntryToCharacterProfile(const Domain::CharacterLibraryEntry& Entry) const
{
    CharacterProfile Character;
    Character.CharacterName = Entry.Metadata.DisplayName;
    Character.Personality   = Entry.Metadata.Personality;

    for (const QString& LanguageCode : Services::ModelLibraryRepository::GetSupportedLanguageCodes())
    {
        const Domain::LanguageModelMetadata Language = Entry.Metadata.Languages.value(LanguageCode);

        LanguageModelSettings Model;
        Model.PthModelPath  = Language.PthModelFile;
        Model.CkptModelPath = Language.CkptModelFile;
        Model.SynthesisRate = Language.SynthesisRate;
        Model.VoiceRate     = Language.VoiceRate;
        Model.Temperature   = Language.Temperature;
        Character.ModelsByLanguage.insert(LanguageCode, Model);

        std::vector<VoicePreset> Voices;
        Voices.reserve(Language.Tones.size());
        for (const Domain::ModelToneMetadata& Tone : Language.Tones)
        {
            VoicePreset Preset;
            Preset.ToneName     = Tone.DisplayName;
            Preset.AudioPath    = Tone.AudioFile;
            Preset.SubtitleText = Tone.SubtitleText;
            Voices.push_back(Preset);
        }

        Character.VoicesByLanguage.insert(LanguageCode, Voices);
    }

    return Character;
}

Domain::CharacterModelMetadata SettingsWindow::ConvertCharacterProfileToMetadata(
    const CharacterProfile& Character,
    const Domain::CharacterModelMetadata& ExistingMetadata) const
{
    Domain::CharacterModelMetadata Metadata = ExistingMetadata;
    Metadata.DisplayName = NormalizeDisplayName(Character.CharacterName, ExistingMetadata.CharacterId);
    Metadata.Personality = Character.Personality;

    for (const QString& LanguageCode : Services::ModelLibraryRepository::GetSupportedLanguageCodes())
    {
        Domain::LanguageModelMetadata Language;

        const LanguageModelSettings Model = Character.ModelsByLanguage.value(LanguageCode);
        Language.PthModelFile  = QFileInfo(Model.PthModelPath).fileName();
        Language.CkptModelFile = QFileInfo(Model.CkptModelPath).fileName();
        Language.SynthesisRate = std::clamp(Model.SynthesisRate, 0.6, 1.5);
        Language.VoiceRate     = std::clamp(Model.VoiceRate, 0.6, 1.5);
        Language.Temperature   = std::clamp(Model.Temperature, 0.3, 1.3);

        const std::vector<VoicePreset> Voices = Character.VoicesByLanguage.value(LanguageCode);
        const std::vector<Domain::ModelToneMetadata> ExistingTones = ExistingMetadata.Languages.value(LanguageCode).Tones;
        Language.Tones.reserve(Voices.size());
        for (int VoiceIndex = 0; VoiceIndex < static_cast<int>(Voices.size()); ++VoiceIndex)
        {
            const VoicePreset& Preset = Voices[static_cast<std::size_t>(VoiceIndex)];

            Domain::ModelToneMetadata Tone;
            Tone.ToneId       = VoiceIndex < static_cast<int>(ExistingTones.size())
                ? ExistingTones[static_cast<std::size_t>(VoiceIndex)].ToneId
                : QStringLiteral("tone-%1").arg(VoiceIndex + 1, 3, 10, QLatin1Char('0'));
            Tone.DisplayName  = Preset.ToneName;
            Tone.AudioFile    = QFileInfo(Preset.AudioPath).fileName();
            Tone.SubtitleText = Preset.SubtitleText;
            Language.Tones.push_back(Tone);
        }

        Metadata.Languages.insert(LanguageCode, Language);
    }

    return Metadata;
}

Domain::CharacterLibraryEntry* SettingsWindow::GetCurrentModelEntry()
{
    if (CurrentCharacterIndex < 0 || CurrentCharacterIndex >= static_cast<int>(ModelEntries.size()))
    {
        return nullptr;
    }

    return &ModelEntries[static_cast<std::size_t>(CurrentCharacterIndex)];
}

const Domain::CharacterLibraryEntry* SettingsWindow::GetCurrentModelEntry() const
{
    if (CurrentCharacterIndex < 0 || CurrentCharacterIndex >= static_cast<int>(ModelEntries.size()))
    {
        return nullptr;
    }

    return &ModelEntries[static_cast<std::size_t>(CurrentCharacterIndex)];
}

QString SettingsWindow::ExtractFirstLocalFilePath(const QList<QUrl>& Urls) const
{
    for (const QUrl& Url : Urls)
    {
        if (Url.isLocalFile())
        {
            return Url.toLocalFile();
        }
    }

    return QString();
}

QWidget* SettingsWindow::GetDropTargetWidget(QObject* WatchedObject) const
{
    if (WatchedObject == Ui->PthModelPathLineEdit)
    {
        return Ui->PthModelPathLineEdit;
    }

    if (WatchedObject == Ui->CkptModelPathLineEdit)
    {
        return Ui->CkptModelPathLineEdit;
    }

    for (const VoiceRowWidgets& Row : VoiceRows)
    {
        if (WatchedObject == Row.AudioPathLineEdit)
        {
            return Row.AudioPathLineEdit;
        }
    }

    return nullptr;
}

QWidget* SettingsWindow::GetVoiceRowForAudioField(QWidget* AudioPathLineEdit) const
{
    for (const VoiceRowWidgets& Row : VoiceRows)
    {
        if (Row.AudioPathLineEdit == AudioPathLineEdit)
        {
            return Row.RowWidget;
        }
    }

    return nullptr;
}

int SettingsWindow::GetVoiceRowIndexForAudioField(QWidget* AudioPathLineEdit) const
{
    for (int RowIndex = 0; RowIndex < static_cast<int>(VoiceRows.size()); ++RowIndex)
    {
        if (VoiceRows[static_cast<std::size_t>(RowIndex)].AudioPathLineEdit == AudioPathLineEdit)
        {
            return RowIndex;
        }
    }

    return -1;
}

QString SettingsWindow::GetDropFieldFileName(QWidget* TargetWidget) const
{
    if (TargetWidget == Ui->PthModelPathLineEdit)
    {
        return Ui->PthModelPathLineEdit->property("filePath").toString();
    }

    if (TargetWidget == Ui->CkptModelPathLineEdit)
    {
        return Ui->CkptModelPathLineEdit->property("filePath").toString();
    }

    const int RowIndex = GetVoiceRowIndexForAudioField(TargetWidget);
    const CharacterProfile* Character = GetCurrentCharacter();
    if (Character == nullptr || RowIndex < 0)
    {
        return QString();
    }

    const std::vector<VoicePreset> Voices = Character->VoicesByLanguage.value(CurrentLanguage);
    if (RowIndex >= static_cast<int>(Voices.size()))
    {
        return QString();
    }

    return Voices[static_cast<std::size_t>(RowIndex)].AudioPath;
}

QString SettingsWindow::GetDropFieldFilePath(QWidget* TargetWidget) const
{
    const Domain::CharacterLibraryEntry* Entry = GetCurrentModelEntry();
    if (Entry == nullptr)
    {
        return QString();
    }

    const QString RawFileName = GetDropFieldFileName(TargetWidget);
    if (RawFileName.isEmpty() || QFileInfo(RawFileName).isAbsolute())
    {
        return QString();
    }

    const QString FileName = QFileInfo(RawFileName).fileName();
    return QDir(ModelRepository.GetLanguageDirectoryPath(Entry->CharacterId, CurrentLanguage)).filePath(FileName);
}

QString SettingsWindow::GetDropFieldLocationPath(QWidget* TargetWidget) const
{
    const Domain::CharacterLibraryEntry* Entry = GetCurrentModelEntry();
    const QString DefaultLocationPath = (Entry == nullptr || bIsPendingCharacterId(Entry->CharacterId))
        ? ModelRepository.GetModelsRootPath()
        : ModelRepository.GetLanguageDirectoryPath(Entry->CharacterId, CurrentLanguage);

    const QString RawFilePath = GetDropFieldFileName(TargetWidget);
    if (RawFilePath.isEmpty())
    {
        const QDir DefaultDirectory(DefaultLocationPath);
        return DefaultDirectory.exists() ? DefaultDirectory.absolutePath() : QString();
    }

    const QFileInfo RawFileInfo(RawFilePath);
    if (RawFileInfo.isAbsolute())
    {
        const QDir SourceDirectory = RawFileInfo.absoluteDir();
        return SourceDirectory.exists() ? SourceDirectory.absolutePath() : QString();
    }

    const QString LibraryFilePath = GetDropFieldFilePath(TargetWidget);
    if (LibraryFilePath.isEmpty())
    {
        const QDir DefaultDirectory(DefaultLocationPath);
        return DefaultDirectory.exists() ? DefaultDirectory.absolutePath() : QString();
    }

    const QFileInfo LibraryFileInfo(LibraryFilePath);
    if (LibraryFileInfo.exists())
    {
        return LibraryFileInfo.absolutePath();
    }

    const QDir LibraryDirectory = LibraryFileInfo.absoluteDir();
    return LibraryDirectory.exists() ? LibraryDirectory.absolutePath() : QString();
}

void SettingsWindow::SetDropFieldFileValue(QWidget* TargetWidget, const QString& FilePath)
{
    if (TargetWidget == nullptr)
    {
        return;
    }

    TargetWidget->setProperty("filePath", FilePath);

    QLineEdit* LineEdit = qobject_cast<QLineEdit*>(TargetWidget);
    if (LineEdit != nullptr)
    {
        LineEdit->setText(QFileInfo(FilePath).fileName());
    }

    CharacterProfile* Character = GetCurrentCharacter();
    if (Character == nullptr)
    {
        return;
    }

    if (TargetWidget == Ui->PthModelPathLineEdit)
    {
        Character->ModelsByLanguage[CurrentLanguage].PthModelPath = FilePath;
    }
    else if (TargetWidget == Ui->CkptModelPathLineEdit)
    {
        Character->ModelsByLanguage[CurrentLanguage].CkptModelPath = FilePath;
    }
    else
    {
        const int RowIndex = GetVoiceRowIndexForAudioField(TargetWidget);
        std::vector<VoicePreset>& Voices = Character->VoicesByLanguage[CurrentLanguage];
        if (RowIndex >= 0 && RowIndex < static_cast<int>(Voices.size()))
        {
            Voices[static_cast<std::size_t>(RowIndex)].AudioPath = FilePath;
        }
    }

    MarkUnsavedChanges();
}

bool SettingsWindow::bIsPendingCharacterId(const QString& CharacterId) const
{
    return CharacterId.startsWith(QStringLiteral("__pending_character_"));
}

bool SettingsWindow::bPrepareCharacterEntryForSave(int CharacterIndex)
{
    if (CharacterIndex < 0 || CharacterIndex >= static_cast<int>(ModelEntries.size()) || CharacterIndex >= static_cast<int>(Settings.Characters.size()))
    {
        return false;
    }

    Domain::CharacterLibraryEntry& Entry = ModelEntries[static_cast<std::size_t>(CharacterIndex)];
    if (!bIsPendingCharacterId(Entry.CharacterId))
    {
        return true;
    }

    const QString DisplayName = NormalizeDisplayName(Settings.Characters[static_cast<std::size_t>(CharacterIndex)].CharacterName, QStringLiteral("NewCharacter"));
    const Domain::CharacterLibraryEntry CreatedEntry = ModelRepository.CreateCharacter(DisplayName);
    if (CreatedEntry.CharacterId.isEmpty())
    {
        qWarning() << "Failed to create model character:" << ModelRepository.GetLastError();
        return false;
    }

    Entry = CreatedEntry;
    return true;
}

bool SettingsWindow::bImportPendingFilesForSave(int CharacterIndex)
{
    if (CharacterIndex < 0 || CharacterIndex >= static_cast<int>(ModelEntries.size()) || CharacterIndex >= static_cast<int>(Settings.Characters.size()))
    {
        return false;
    }

    Domain::CharacterLibraryEntry& Entry = ModelEntries[static_cast<std::size_t>(CharacterIndex)];
    CharacterProfile& Character = Settings.Characters[static_cast<std::size_t>(CharacterIndex)];

    for (const QString& LanguageCode : Services::ModelLibraryRepository::GetSupportedLanguageCodes())
    {
        LanguageModelSettings& Model = Character.ModelsByLanguage[LanguageCode];
        if (QFileInfo(Model.PthModelPath).isAbsolute())
        {
            Domain::CharacterModelMetadata UpdatedMetadata;
            if (!ModelRepository.ImportModelFile(Entry.CharacterId, LanguageCode, Model.PthModelPath, &UpdatedMetadata))
            {
                qWarning() << "PTH model import failed:" << ModelRepository.GetLastError();
                return false;
            }

            Entry.Metadata = UpdatedMetadata;
            Model.PthModelPath = UpdatedMetadata.Languages.value(LanguageCode).PthModelFile;
        }

        if (QFileInfo(Model.CkptModelPath).isAbsolute())
        {
            Domain::CharacterModelMetadata UpdatedMetadata;
            if (!ModelRepository.ImportModelFile(Entry.CharacterId, LanguageCode, Model.CkptModelPath, &UpdatedMetadata))
            {
                qWarning() << "CKPT model import failed:" << ModelRepository.GetLastError();
                return false;
            }

            Entry.Metadata = UpdatedMetadata;
            Model.CkptModelPath = UpdatedMetadata.Languages.value(LanguageCode).CkptModelFile;
        }

        std::vector<VoicePreset>& Voices = Character.VoicesByLanguage[LanguageCode];
        for (int VoiceIndex = 0; VoiceIndex < static_cast<int>(Voices.size()); ++VoiceIndex)
        {
            VoicePreset& Preset = Voices[static_cast<std::size_t>(VoiceIndex)];
            if (!QFileInfo(Preset.AudioPath).isAbsolute())
            {
                continue;
            }

            Domain::CharacterModelMetadata UpdatedMetadata;
            if (!ModelRepository.ImportVoiceFileForTone(Entry.CharacterId, LanguageCode, VoiceIndex, Preset.AudioPath, &UpdatedMetadata))
            {
                qWarning() << "Voice file import failed:" << ModelRepository.GetLastError();
                return false;
            }

            Entry.Metadata = UpdatedMetadata;
            const std::vector<Domain::ModelToneMetadata> Tones = UpdatedMetadata.Languages.value(LanguageCode).Tones;
            if (VoiceIndex < static_cast<int>(Tones.size()))
            {
                Preset.AudioPath = Tones[static_cast<std::size_t>(VoiceIndex)].AudioFile;
            }
            else if (!Tones.empty())
            {
                Preset.AudioPath = Tones.back().AudioFile;
            }
        }
    }

    return true;
}

void SettingsWindow::SetDropHoverState(QWidget* TargetWidget, bool bIsHovered) const
{
    if (TargetWidget == nullptr)
    {
        return;
    }

    if (TargetWidget->property("dropHover").toBool() == bIsHovered)
    {
        return;
    }

    TargetWidget->setProperty("dropHover", bIsHovered);
    TargetWidget->style()->unpolish(TargetWidget);
    TargetWidget->style()->polish(TargetWidget);
    TargetWidget->update();
}

void SettingsWindow::ClearDropHoverState() const
{
    SetDropHoverState(Ui->PthModelPathLineEdit, false);
    SetDropHoverState(Ui->CkptModelPathLineEdit, false);

    for (const VoiceRowWidgets& Row : VoiceRows)
    {
        SetDropHoverState(Row.AudioPathLineEdit, false);
    }
}

void SettingsWindow::ApplyDroppedFilePathToTarget(QWidget* TargetWidget, const QString& FilePath)
{
    if (TargetWidget == Ui->PthModelPathLineEdit || TargetWidget == Ui->CkptModelPathLineEdit)
    {
        ApplyDroppedFilePath(FilePath);
        return;
    }

    QWidget* VoiceRowWidget = GetVoiceRowForAudioField(TargetWidget);
    if (VoiceRowWidget != nullptr)
    {
        ImportVoiceFileForRow(VoiceRowWidget, FilePath);
    }
}

bool SettingsWindow::bCanAcceptDroppedFile(QWidget* TargetWidget, const QString& FilePath) const
{
    const QString Suffix = QFileInfo(FilePath).suffix().toLower();
    if (TargetWidget == Ui->PthModelPathLineEdit)
    {
        return Suffix == QStringLiteral("pth");
    }

    if (TargetWidget == Ui->CkptModelPathLineEdit)
    {
        return Suffix == QStringLiteral("ckpt");
    }

    if (GetVoiceRowForAudioField(TargetWidget) != nullptr)
    {
        return Suffix == QStringLiteral("wav") || Suffix == QStringLiteral("mp3");
    }

    return false;
}

bool SettingsWindow::bIsAudioFile(const QString& FilePath) const
{
    const QString Suffix = QFileInfo(FilePath).suffix().toLower();
    return Suffix == QStringLiteral("wav") || Suffix == QStringLiteral("mp3");
}

QString SettingsWindow::BuildHotkeyTextFromKeyEvent(QKeyEvent* Event) const
{
    if (Event == nullptr)
    {
        return QString();
    }

    const int Key = Event->key();
    if (Key == Qt::Key_Control || Key == Qt::Key_Shift || Key == Qt::Key_Alt || Key == Qt::Key_Meta)
    {
        return QString();
    }

    QString KeyText;
    if (Key >= Qt::Key_A && Key <= Qt::Key_Z)
    {
        KeyText = QChar(QLatin1Char(static_cast<char>('A' + (Key - Qt::Key_A))));
    }
    else if (Key >= Qt::Key_0 && Key <= Qt::Key_9)
    {
        KeyText = QChar(QLatin1Char(static_cast<char>('0' + (Key - Qt::Key_0))));
    }
    else if (Key >= Qt::Key_F1 && Key <= Qt::Key_F24)
    {
        KeyText = QStringLiteral("F%1").arg(Key - Qt::Key_F1 + 1);
    }
    else if (Key == Qt::Key_Space)
    {
        KeyText = QStringLiteral("Space");
    }
    else if (Key == Qt::Key_Return || Key == Qt::Key_Enter)
    {
        KeyText = QStringLiteral("Enter");
    }

    if (KeyText.isEmpty())
    {
        return QString();
    }

    QStringList Parts;
    const Qt::KeyboardModifiers Modifiers = HotkeyRecordingModifiers | Event->modifiers();
    if ((Modifiers & Qt::ControlModifier) != 0)
    {
        Parts << QStringLiteral("Ctrl");
    }
    if ((Modifiers & Qt::ShiftModifier) != 0)
    {
        Parts << QStringLiteral("Shift");
    }
    if ((Modifiers & Qt::AltModifier) != 0)
    {
        Parts << QStringLiteral("Alt");
    }
    if ((Modifiers & Qt::MetaModifier) != 0)
    {
        Parts << QStringLiteral("Win");
    }

    if (Parts.isEmpty())
    {
        return QString();
    }

    Parts << KeyText;
    return Parts.join(QLatin1Char('+'));
}

void SettingsWindow::SetHotkeyRecordingVisualState(bool bIsRecording)
{
    Ui->HotkeyButton->setProperty("recording", bIsRecording);
    Ui->HotkeyButton->style()->unpolish(Ui->HotkeyButton);
    Ui->HotkeyButton->style()->polish(Ui->HotkeyButton);
    Ui->HotkeyButton->update();
}

bool SettingsWindow::bCanStartDrag(const QPoint& Position) const
{
    constexpr int DragZoneHeight = 56;

    if (Position.y() > DragZoneHeight)
    {
        return false;
    }

    const QWidget* TargetWidget = childAt(Position);
    while (TargetWidget != nullptr)
    {
        if (qobject_cast<const QToolButton*>(TargetWidget) != nullptr || qobject_cast<const QPushButton*>(TargetWidget) != nullptr)
        {
            return false;
        }

        TargetWidget = TargetWidget->parentWidget();
    }

    return true;
}
}
