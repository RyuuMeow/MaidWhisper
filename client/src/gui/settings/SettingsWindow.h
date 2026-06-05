#pragma once

#include "domain/model/model_library.h"
#include "domain/backend/backend_status.h"
#include "domain/settings/settings_data.h"
#include "domain/status/app_status.h"
#include "services/llm/llm_provider_repository.h"
#include "services/model/model_library_repository.h"
#include "services/system/github_release_update_checker.h"

#include <QList>
#include <QPoint>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QWidget>

#include <memory>
#include <vector>

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QEvent;
class QFrame;
class QKeyEvent;
class QLabel;
class QLineEdit;
class QListView;
class QMouseEvent;
class QPushButton;
class QToolButton;
class QShowEvent;
class QSlider;
class QTimer;
class QTextEdit;
class QWidget;

namespace Ui
{
class SettingsWindow;
}

namespace MaidWhisper::Gui
{
using CharacterProfile = Domain::CharacterProfile;
using LanguageModelSettings = Domain::LanguageModelSettings;
using SettingsData     = Domain::SettingsData;
using VoicePreset      = Domain::VoicePreset;

class AppLogFilterProxyModel;
class AppLogItemDelegate;
class AppLogListModel;

class SettingsWindow final : public QWidget
{
    Q_OBJECT

public:
    // === Lifecycle ===
    explicit SettingsWindow(QWidget* Parent = nullptr);
    ~SettingsWindow() override;

    // === Data API ===
    void SetSettingsData(const SettingsData& NewSettingsData);
    SettingsData GetSettingsData() const;
    void SetBackendHealthChecking(const QString& BackendApiUrl);
    void SetBackendHealthStatus(const Domain::BackendHealthResult& Result);
    void SetAudioCacheInfo(const QString& CachePath, qint64 CacheSizeBytes);
    void SetAudioCacheStatus(const QString& Message, const QString& State);
    void SetLogEvents(const std::vector<Domain::AppLogEvent>& NewLogEvents);
    void AppendLogEvent(const Domain::AppLogEvent& Event);
    void ShowNearPoint(const QPoint& GlobalPosition);
    void SetAlwaysOnTop(bool bShouldStayOnTop);
    void BringToFront();

signals:
    // === Data Events ===
    void SettingsSaved(const MaidWhisper::Gui::SettingsData& SavedData);
    void SettingsCancelled();
    void BackendHealthCheckRequested(const QString& BackendApiUrl);
    void ClearAudioCacheRequested();
    void RestartRequested();

protected:
    // === Events ===
    bool eventFilter(QObject* WatchedObject, QEvent* Event) override;
    void mouseMoveEvent(QMouseEvent* Event) override;
    void mousePressEvent(QMouseEvent* Event) override;
    void mouseReleaseEvent(QMouseEvent* Event) override;
    void closeEvent(QCloseEvent* Event) override;
    void showEvent(QShowEvent* Event) override;

private:
    struct VoiceRowWidgets
    {
        QWidget*   RowWidget         = nullptr;
        QWidget*   BodyWidget        = nullptr;
        QToolButton* CollapseButton   = nullptr;
        QLineEdit* ToneLineEdit      = nullptr;
        QLineEdit* AudioPathLineEdit = nullptr;
        QTextEdit* SubtitleTextEdit  = nullptr;
    };

    // === Setup ===
    void ApplyWindowBehavior();
    void LoadStyleSheet();
    void SetupControls();
    void SetupAiOptimizeSection();
    void SetupDataSection();
    void SetupNavigation();
    void MoveToDefaultPosition();

    // === Rendering ===
    void PopulateAllFields();
    void PopulateCharacterList();
    void PopulateCharacterDetail(int CharacterIndex);
    void PopulateModelFields(const QString& LanguageCode);
    void PopulateVoiceRows(const QString& LanguageCode);
    void ApplyLogFilters();
    void CopySelectedLogLines() const;
    bool IsLogScrolledToBottom() const;
    void RequestLogScrollToBottomIfNeeded();
    void CancelLogStickyScroll();
    void ScrollLogToBottomNow();
    void ReloadModelLibrary();
    void SetActiveNavigationIndex(int PageIndex);
    void SetActiveLanguageCode(const QString& LanguageCode);

    // === Data Sync ===
    void CommitCurrentUiToData();
    void CommitCurrentCharacterToData(SettingsData& TargetData) const;
    void CommitCurrentModelFieldsToData(SettingsData& TargetData) const;
    void CommitCurrentVoiceRowsToData(SettingsData& TargetData) const;
    CharacterProfile* GetCurrentCharacter();
    const CharacterProfile* GetCurrentCharacter() const;
    LanguageModelSettings* GetCurrentLanguageModel();
    const LanguageModelSettings* GetCurrentLanguageModel() const;

    // === Interaction ===
    void AddCharacter();
    void RemoveCurrentCharacter();
    void AddVoicePreset(const QString& AudioPath = QString());
    void RemoveVoiceRow(QWidget* RowWidget);
    void ToggleVoiceRow(QWidget* RowWidget);
    void HandleCharacterChanged(int NewCharacterIndex);
    void HandleCharacterNameChanged(const QString& NewName);
    void HandleLanguageChanged(const QString& NewLanguageCode);
    void HandleSaveClicked();
    void HandleCancelClicked();
    void PromptForRestartAfterInterfaceLanguageChange();
    void BeginReleaseUpdateCheck();
    void HandleReleaseUpdateCheckCompleted(const Services::GitHubReleaseUpdateResult& Result);
    void SetReleaseUpdateStatus(const QString& Message, const QString& State);
    void BeginHotkeyRecording();
    void FinishHotkeyRecording(const QString& HotkeyText);
    void CancelHotkeyRecording();
    void HandleDroppedFiles(const QList<QUrl>& Urls);
    void ApplyDroppedFilePath(const QString& FilePath);
    void BrowseGptSovitsLaunchScript();
    void BrowseAndImportModelFile(const QString& FileType);
    void BrowseAndImportVoiceFile(QWidget* RowWidget);
    void ImportVoiceFileForRow(QWidget* RowWidget, const QString& FilePath);
    void ShowDropFieldContextMenu(QWidget* TargetWidget, const QPoint& LocalPosition);
    void ClearDropField(QWidget* TargetWidget, bool bShouldDeleteFile);
    void OpenDropFieldLocation(QWidget* TargetWidget) const;
    bool SaveAllChanges();
    bool SaveModelLibraryMetadata();
    bool ConfirmCloseWithUnsavedChanges();
    void MarkUnsavedChanges();
    void UpdateSaveButtonState();
    void ResetDraftToBaseline();
    void UpdateBackendHealthControls();
    void ApplyBackendHealthStatusStyle(const QString& StatusLevel);
    void PopulateAiPromptComboBox();
    void PopulateLlmProviderComboBox();
    void ApplySelectedLlmProviderPreset();
    void ScheduleLlmModelDiscovery();
    void RequestLlmModelDiscovery();
    void HandleLlmModelDiscoveryCompleted(const Services::LlmProviderModelDiscoveryResult& Result);
    void PopulateLlmModelOptions(const QStringList& Models, const QString& PreferredModel);
    void SetLlmModelDiscoveryStatus(const QString& Message, const QString& State);
    void UpdatePersonaCreativityLabel();
    void UpdateAiOptimizeControls();
    void UpdateGptSovitsLifecycleControls();
    void UpdateSynthesisParameterLabels();

    // === Helpers ===
    QWidget* CreateVoiceRow(const VoicePreset& Preset);
    QString BuildDefaultCharacterName() const;
    QString BuildPendingCharacterId() const;
    QString FindPreferredLanguageForCharacter(const CharacterProfile& Character) const;
    Domain::CharacterLibraryEntry BuildPendingCharacterEntry(const QString& DisplayName) const;
    CharacterProfile ConvertModelEntryToCharacterProfile(const Domain::CharacterLibraryEntry& Entry) const;
    Domain::CharacterModelMetadata ConvertCharacterProfileToMetadata(const CharacterProfile& Character, const Domain::CharacterModelMetadata& ExistingMetadata) const;
    Domain::CharacterLibraryEntry* GetCurrentModelEntry();
    const Domain::CharacterLibraryEntry* GetCurrentModelEntry() const;
    QString ExtractFirstLocalFilePath(const QList<QUrl>& Urls) const;
    QWidget* GetDropTargetWidget(QObject* WatchedObject) const;
    QWidget* GetVoiceRowForAudioField(QWidget* AudioPathLineEdit) const;
    int GetVoiceRowIndexForAudioField(QWidget* AudioPathLineEdit) const;
    QString GetDropFieldFileName(QWidget* TargetWidget) const;
    QString GetDropFieldFilePath(QWidget* TargetWidget) const;
    QString GetDropFieldLocationPath(QWidget* TargetWidget) const;
    void SetDropFieldFileValue(QWidget* TargetWidget, const QString& FilePath);
    bool bIsPendingCharacterId(const QString& CharacterId) const;
    bool bPrepareCharacterEntryForSave(int CharacterIndex);
    bool bImportPendingFilesForSave(int CharacterIndex);
    void SetDropHoverState(QWidget* TargetWidget, bool bIsHovered) const;
    void ClearDropHoverState() const;
    void ApplyDroppedFilePathToTarget(QWidget* TargetWidget, const QString& FilePath);
    bool bCanAcceptDroppedFile(QWidget* TargetWidget, const QString& FilePath) const;
    bool bIsAudioFile(const QString& FilePath) const;
    bool bCanStartDrag(const QPoint& Position) const;
    QString BuildHotkeyTextFromKeyEvent(QKeyEvent* Event) const;
    void SetHotkeyRecordingVisualState(bool bIsRecording);

    // === UI ===
    std::unique_ptr<Ui::SettingsWindow> Ui;
    QButtonGroup*                       NavigationButtonGroup = nullptr;
    QButtonGroup*                       LanguageButtonGroup   = nullptr;
    AppLogListModel*                    LogModel              = nullptr;
    AppLogFilterProxyModel*             LogProxyModel         = nullptr;
    AppLogItemDelegate*                 LogItemDelegate       = nullptr;
    QTimer*                             LogAutoScrollTimer    = nullptr;
    QPushButton*                        LlmNavButton          = nullptr;
    QWidget*                            LlmPage               = nullptr;
    int                                 LlmPageIndex          = -1;
    QPushButton*                        DataNavButton         = nullptr;
    QWidget*                            DataPage              = nullptr;
    int                                 DataPageIndex         = -1;
    QLabel*                             AudioCachePathValueLabel = nullptr;
    QLabel*                             AudioCacheSizeValueLabel = nullptr;
    QLabel*                             AudioCacheStatusLabel = nullptr;
    QPushButton*                        ClearAudioCacheButton = nullptr;
    QCheckBox*                          ClearCacheWhenPanelClosesCheckBox = nullptr;
    QFrame*                             LlmConfigSectionFrame = nullptr;
    QFrame*                             AiPersonaSectionFrame = nullptr;
    QFrame*                             AiTranslationSectionFrame = nullptr;
    QFrame*                             AiPersonaFieldsFrame = nullptr;
    QFrame*                             AiTranslationFieldsFrame = nullptr;
    QCheckBox*                          AiPersonaEnabledCheckBox = nullptr;
    QSlider*                            AiPersonaCreativitySlider = nullptr;
    QLabel*                             AiPersonaCreativityValueLabel = nullptr;
    QLabel*                             AiPersonaCreativityDescriptionLabel = nullptr;
    QCheckBox*                          AiTranslationEnabledCheckBox = nullptr;
    QComboBox*                          LlmProviderComboBox = nullptr;
    QLineEdit*                          LlmEndpointLineEdit = nullptr;
    QComboBox*                          LlmModelComboBox = nullptr;
    QToolButton*                        LlmModelDiscoveryRefreshButton = nullptr;
    QLabel*                             LlmModelDiscoveryStatusLabel = nullptr;
    QLineEdit*                          LlmApiKeyLineEdit = nullptr;
    QComboBox*                          AiChinesePreferenceComboBox = nullptr;
    QComboBox*                          AiSystemPromptComboBox = nullptr;
    QComboBox*                          BackgroundTriggerLanguageStrategyComboBox = nullptr;
    QComboBox*                          PanelTriggerLanguageStrategyComboBox = nullptr;
    QLabel*                             CharacterPersonalityFieldLabel = nullptr;
    QTextEdit*                          CharacterPersonalityTextEdit = nullptr;
    QToolButton*                        BackendHealthCheckButton = nullptr;
    QLabel*                             BackendHealthStatusLabel = nullptr;
    bool                                bLogAutoScrollPending = false;
    bool                                bLogFollowTailEnabled = true;
    bool                                bIsAutoScrollingLog   = false;
    std::vector<VoiceRowWidgets>        VoiceRows;

    // === State ===
    Services::ModelLibraryRepository          ModelRepository;
    Services::LlmProviderRepository           LlmProviderRepository;
    Services::GitHubReleaseUpdateChecker      ReleaseUpdateChecker;
    std::vector<Domain::CharacterLibraryEntry> ModelEntries;
    std::vector<Domain::CharacterLibraryEntry> BaselineModelEntries;
    std::vector<QString>                       PendingDeletedCharacterIds;
    std::vector<QString>                       PendingDeletedFilePaths;
    SettingsData                              Settings;
    SettingsData                              BaselineSettings;
    int                                       CurrentCharacterIndex = -1;
    QString                                   CurrentLanguage       = QStringLiteral("zh");
    bool                                      bIsPopulating         = false;
    bool                                      bIsDragging           = false;
    bool                                      bHasUnsavedChanges    = false;
    bool                                      bIsClosingAccepted    = false;
    bool                                      bCloseSavedDuringPrompt = false;
    bool                                      bUseDefaultPositionOnNextShow = true;
    bool                                      bIsRecordingHotkey    = false;
    bool                                      bAlwaysOnTop          = true;
    QTimer*                                   LlmModelDiscoveryDebounceTimer = nullptr;
    int                                       ActiveLlmModelDiscoveryRequestId = 0;
    int                                       ActiveReleaseUpdateRequestId = 0;
    QString                                   HotkeyBeforeRecording;
    Qt::KeyboardModifiers                     HotkeyRecordingModifiers = Qt::NoModifier;
    QPoint                                    DragOffset;
};
}
