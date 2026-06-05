#include "app/reading/reading_restart_planner.h"
#include "app/reading/reading_selection_coordinator.h"
#include "app/reading/reading_text_preprocess_policy.h"
#include "domain/tts/tts_request.h"
#include "parser/text/text_language_scorer.h"
#include "parser/text/text_segmenter.h"
#include "services/backend/gpt_sovits_lifecycle_policy.h"
#include "services/model/model_library_repository.h"
#include "services/reading/segment_duration_estimator.h"
#include "services/settings/settings_repository.h"
#include "services/tts/tts_http_contract.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QTemporaryDir>
#include <QUuid>

#include <iostream>
#include <vector>

namespace
{
int FailureCount = 0;

void Expect(bool bCondition, const char* Expression, const char* File, int Line)
{
    if (bCondition)
    {
        return;
    }

    ++FailureCount;
    std::cerr << File << ':' << Line << ": expectation failed: " << Expression << '\n';
}

#define EXPECT_TRUE(Expression) Expect((Expression), #Expression, __FILE__, __LINE__)
#define EXPECT_FALSE(Expression) Expect(!(Expression), "!(" #Expression ")", __FILE__, __LINE__)
#define EXPECT_EQ(Actual, Expected) Expect((Actual) == (Expected), #Actual " == " #Expected, __FILE__, __LINE__)

using MaidWhisper::App::ReadingRestartPlanner;
using MaidWhisper::App::ReadingSelectionCoordinator;
using MaidWhisper::App::ReadingTextPreprocessPolicy;
using MaidWhisper::Domain::ReadingRestartLevel;
using MaidWhisper::Domain::ReadingRestartPosition;
using MaidWhisper::Domain::ReadingSelectionChange;
using MaidWhisper::Domain::TtsSegmentRequest;
using MaidWhisper::Domain::TtsSynthesisOptions;
using MaidWhisper::Parser::SegmentationLevel;
using MaidWhisper::Parser::TextLanguageScorer;
using MaidWhisper::Parser::TextSegmenter;
using MaidWhisper::Services::GptSovitsLifecyclePolicy;
using MaidWhisper::Services::ModelLibraryRepository;
using MaidWhisper::Services::SegmentDurationEstimator;
using MaidWhisper::Services::SettingsRepository;
using MaidWhisper::Services::TtsHttpContract;

TtsSynthesisOptions MakeSynthesisOptions()
{
    TtsSynthesisOptions Options;
    Options.BackendApiUrl       = QStringLiteral("http://127.0.0.1:8000");
    Options.CharacterId         = QStringLiteral("alice");
    Options.CharacterDisplayName = QStringLiteral("Alice");
    Options.LanguageCode        = QStringLiteral("zh");
    Options.ToneId              = QStringLiteral("normal");
    Options.ToneDisplayName     = QStringLiteral("Normal");
    Options.PthModelPath        = QStringLiteral("models/alice/alice.pth");
    Options.CkptModelPath       = QStringLiteral("models/alice/alice.ckpt");
    Options.ReferenceAudioPath  = QStringLiteral("models/alice/reference.wav");
    Options.ReferenceText       = QStringLiteral("Reference text");
    Options.SplitMode           = QStringLiteral("mixed_pause");
    Options.PlaybackRate        = 1.0;
    Options.SynthesisRate       = 1.0;
    Options.Temperature         = 1.0;
    return Options;
}

void ExpectDecision(
    ReadingSelectionChange Change,
    bool bPersonaEnabled,
    bool bTranslationEnabled,
    bool bTranslationPreprocessRequired,
    ReadingRestartLevel ExpectedLevel,
    ReadingRestartPosition ExpectedPosition)
{
    const auto Decision = ReadingRestartPlanner::Plan(
        Change,
        bPersonaEnabled,
        bTranslationEnabled,
        bTranslationPreprocessRequired);
    EXPECT_EQ(Decision.Level, ExpectedLevel);
    EXPECT_EQ(Decision.Position, ExpectedPosition);
}

void TestReadingRestartPlanner()
{
    ExpectDecision(
        ReadingSelectionChange::Character,
        false,
        false,
        false,
        ReadingRestartLevel::Synthesis,
        ReadingRestartPosition::PreserveCurrentSegment);
    ExpectDecision(
        ReadingSelectionChange::Character,
        true,
        false,
        false,
        ReadingRestartLevel::Ai,
        ReadingRestartPosition::FromBeginning);
    ExpectDecision(
        ReadingSelectionChange::Character,
        false,
        true,
        true,
        ReadingRestartLevel::Ai,
        ReadingRestartPosition::FromBeginning);
    ExpectDecision(
        ReadingSelectionChange::Language,
        false,
        false,
        false,
        ReadingRestartLevel::Synthesis,
        ReadingRestartPosition::FromBeginning);
    ExpectDecision(
        ReadingSelectionChange::Language,
        false,
        true,
        false,
        ReadingRestartLevel::Ai,
        ReadingRestartPosition::FromBeginning);
    ExpectDecision(
        ReadingSelectionChange::Language,
        true,
        false,
        false,
        ReadingRestartLevel::Ai,
        ReadingRestartPosition::FromBeginning);
    ExpectDecision(
        ReadingSelectionChange::Language,
        false,
        true,
        true,
        ReadingRestartLevel::Ai,
        ReadingRestartPosition::FromBeginning);
    ExpectDecision(
        ReadingSelectionChange::Tone,
        true,
        true,
        true,
        ReadingRestartLevel::Synthesis,
        ReadingRestartPosition::PreserveCurrentSegment);
    ExpectDecision(
        ReadingSelectionChange::SynthesisConfig,
        false,
        false,
        false,
        ReadingRestartLevel::Synthesis,
        ReadingRestartPosition::PreserveCurrentSegment);
    ExpectDecision(
        ReadingSelectionChange::SplitMode,
        false,
        false,
        false,
        ReadingRestartLevel::Segment,
        ReadingRestartPosition::FromBeginning);
}

void TestReadingSelectionCoordinator()
{
    const TtsSynthesisOptions InitialOptions = MakeSynthesisOptions();

    ReadingSelectionCoordinator Coordinator;
    EXPECT_FALSE(Coordinator.bIsInitialized());
    Coordinator.Initialize(InitialOptions, SegmentationLevel::MixedPause);
    EXPECT_TRUE(Coordinator.bIsInitialized());
    EXPECT_FALSE(Coordinator.bHasPendingSelection());

    TtsSynthesisOptions CharacterOptions = InitialOptions;
    CharacterOptions.CharacterId = QStringLiteral("bob");
    Coordinator.UpdateDraftSelection(CharacterOptions, SegmentationLevel::MixedPause);
    EXPECT_TRUE(Coordinator.bHasPendingSelection());

    const auto CharacterApply = Coordinator.ApplyDraftSelection(false, false, false);
    EXPECT_TRUE(CharacterApply.has_value());
    EXPECT_EQ(CharacterApply->Restart.Level, ReadingRestartLevel::Synthesis);
    EXPECT_EQ(CharacterApply->Restart.Position, ReadingRestartPosition::PreserveCurrentSegment);
    EXPECT_FALSE(Coordinator.bHasPendingSelection());

    ReadingSelectionCoordinator PersonaCoordinator;
    PersonaCoordinator.Initialize(InitialOptions, SegmentationLevel::MixedPause);
    PersonaCoordinator.UpdateDraftSelection(CharacterOptions, SegmentationLevel::MixedPause);
    const auto PersonaApply = PersonaCoordinator.ApplyDraftSelection(true, false, false);
    EXPECT_TRUE(PersonaApply.has_value());
    EXPECT_EQ(PersonaApply->Restart.Level, ReadingRestartLevel::Ai);
    EXPECT_EQ(PersonaApply->Restart.Position, ReadingRestartPosition::FromBeginning);

    ReadingSelectionCoordinator MergedCoordinator;
    MergedCoordinator.Initialize(InitialOptions, SegmentationLevel::MixedPause);
    TtsSynthesisOptions MergedOptions = InitialOptions;
    MergedOptions.ToneId = QStringLiteral("soft");
    MergedOptions.SplitMode = QStringLiteral("fine_pause");
    MergedCoordinator.UpdateDraftSelection(MergedOptions, SegmentationLevel::FinePause);
    const auto MergedApply = MergedCoordinator.ApplyDraftSelection(false, false, false);
    EXPECT_TRUE(MergedApply.has_value());
    EXPECT_EQ(MergedApply->Restart.Level, ReadingRestartLevel::Segment);
    EXPECT_EQ(MergedApply->Restart.Position, ReadingRestartPosition::FromBeginning);

    ReadingSelectionCoordinator PlaybackCoordinator;
    PlaybackCoordinator.Initialize(InitialOptions, SegmentationLevel::MixedPause);
    PlaybackCoordinator.UpdateImmediatePlaybackRate(1.25);
    EXPECT_FALSE(PlaybackCoordinator.bHasPendingSelection());
    EXPECT_EQ(PlaybackCoordinator.GetAppliedSelection().SynthesisOptions.PlaybackRate, 1.25);

    ReadingSelectionCoordinator SameLanguageCoordinator;
    SameLanguageCoordinator.Initialize(InitialOptions, SegmentationLevel::MixedPause);
    SameLanguageCoordinator.UpdateDraftSelection(CharacterOptions, SegmentationLevel::MixedPause);
    const bool bSameLanguageTranslationRequired =
        ReadingTextPreprocessPolicy::bRequiresTranslationPreprocess(
            true,
            QStringLiteral("zh"),
            CharacterOptions.LanguageCode);
    EXPECT_FALSE(bSameLanguageTranslationRequired);
    const auto SameLanguageApply =
        SameLanguageCoordinator.ApplyDraftSelection(false, true, bSameLanguageTranslationRequired);
    EXPECT_TRUE(SameLanguageApply.has_value());
    EXPECT_EQ(SameLanguageApply->Restart.Level, ReadingRestartLevel::Synthesis);
    EXPECT_EQ(SameLanguageApply->Restart.Position, ReadingRestartPosition::PreserveCurrentSegment);

    ReadingSelectionCoordinator SameLanguageSwitchCoordinator;
    SameLanguageSwitchCoordinator.Initialize(InitialOptions, SegmentationLevel::MixedPause);
    TtsSynthesisOptions LanguageOptions = InitialOptions;
    LanguageOptions.LanguageCode = QStringLiteral("ja");
    SameLanguageSwitchCoordinator.UpdateDraftSelection(LanguageOptions, SegmentationLevel::MixedPause);
    const auto SameLanguageSwitchApply =
        SameLanguageSwitchCoordinator.ApplyDraftSelection(false, true, false);
    EXPECT_TRUE(SameLanguageSwitchApply.has_value());
    EXPECT_EQ(SameLanguageSwitchApply->Restart.Level, ReadingRestartLevel::Ai);
    EXPECT_EQ(SameLanguageSwitchApply->Restart.Position, ReadingRestartPosition::FromBeginning);
}

void TestReadingTextPreprocessPolicy()
{
    EXPECT_FALSE(ReadingTextPreprocessPolicy::bRequiresTranslationPreprocess(
        false,
        QStringLiteral("zh"),
        QStringLiteral("en")));
    EXPECT_FALSE(ReadingTextPreprocessPolicy::bRequiresTranslationPreprocess(
        true,
        QStringLiteral(" zh "),
        QStringLiteral("zh")));
    EXPECT_TRUE(ReadingTextPreprocessPolicy::bRequiresTranslationPreprocess(
        true,
        QStringLiteral("zh"),
        QStringLiteral("en")));
    EXPECT_TRUE(ReadingTextPreprocessPolicy::bRequiresTranslationPreprocess(
        true,
        QString(),
        QStringLiteral("zh")));
    EXPECT_TRUE(ReadingTextPreprocessPolicy::bRequiresTranslationPreprocess(
        true,
        QStringLiteral("zh"),
        QString()));

    EXPECT_FALSE(ReadingTextPreprocessPolicy::bRequiresLlmPreprocess(
        false,
        true,
        QStringLiteral("zh"),
        QStringLiteral("zh")));
    EXPECT_TRUE(ReadingTextPreprocessPolicy::bRequiresLlmPreprocess(
        true,
        true,
        QStringLiteral("zh"),
        QStringLiteral("zh")));
    EXPECT_TRUE(ReadingTextPreprocessPolicy::bRequiresLlmPreprocess(
        false,
        true,
        QStringLiteral("zh"),
        QStringLiteral("en")));
}

void ExpectSegments(
    const QString& Text,
    SegmentationLevel Level,
    const std::vector<QString>& ExpectedSegments)
{
    const std::vector<QString> ActualSegments = TextSegmenter::Split(Text, Level);
    EXPECT_EQ(ActualSegments.size(), ExpectedSegments.size());
    if (ActualSegments.size() != ExpectedSegments.size())
    {
        return;
    }

    for (std::size_t Index = 0; Index < ActualSegments.size(); ++Index)
    {
        EXPECT_EQ(ActualSegments[Index], ExpectedSegments[Index]);
    }
}

void TestTextSegmenter()
{
    ExpectSegments(
        QStringLiteral("第一句。第二句！"),
        SegmentationLevel::StrongPause,
        { QStringLiteral("第一句。"), QStringLiteral("第二句！") });
    ExpectSegments(
        QStringLiteral("The project is completed, But bugs remain."),
        SegmentationLevel::MixedPause,
        { QStringLiteral("The project is completed,"), QStringLiteral("But bugs remain.") });
    ExpectSegments(
        QStringLiteral("清單：蘋果、香蕉。"),
        SegmentationLevel::FinePause,
        { QStringLiteral("清單："), QStringLiteral("蘋果、"), QStringLiteral("香蕉。") });
    ExpectSegments(
        QStringLiteral("旁白（先等等。真的嗎？）結束。"),
        SegmentationLevel::StrongPause,
        { QStringLiteral("旁白（先等等。真的嗎？）"), QStringLiteral("結束。") });
    ExpectSegments(
        QStringLiteral("---\n內容。"),
        SegmentationLevel::StrongPause,
        { QStringLiteral("內容。") });
}

void TestTextLanguageScorer()
{
    const auto EmptyResult = TextLanguageScorer::ScoreText(QStringLiteral(" \n\t "));
    EXPECT_EQ(EmptyResult.PrimaryLanguageCode, QStringLiteral("zh"));
    EXPECT_EQ(EmptyResult.SampledCharacterCount, 0);

    const auto ChineseResult = TextLanguageScorer::ScoreText(QStringLiteral("這是一段中文測試。"));
    EXPECT_EQ(ChineseResult.PrimaryLanguageCode, QStringLiteral("zh"));

    const auto JapaneseResult = TextLanguageScorer::ScoreText(QStringLiteral("これは日本語のテストです。"));
    EXPECT_EQ(JapaneseResult.PrimaryLanguageCode, QStringLiteral("ja"));

    const auto EnglishResult = TextLanguageScorer::ScoreText(QStringLiteral("This is an English test."));
    EXPECT_EQ(EnglishResult.PrimaryLanguageCode, QStringLiteral("en"));

    const auto SampledResult = TextLanguageScorer::ScoreText(QStringLiteral("abcdef"), 4);
    EXPECT_EQ(SampledResult.SampledCharacterCount, 4);
    EXPECT_EQ(SampledResult.PrimaryLanguageCode, QStringLiteral("en"));

    const auto MinimumSampleResult = TextLanguageScorer::ScoreText(QStringLiteral("a中"), 0);
    EXPECT_EQ(MinimumSampleResult.SampledCharacterCount, 1);
    EXPECT_EQ(MinimumSampleResult.PrimaryLanguageCode, QStringLiteral("en"));
}

void TestSegmentDurationEstimator()
{
    EXPECT_EQ(
        SegmentDurationEstimator::EstimateDurationMs(QStringLiteral("你好。"), QStringLiteral("zh"), 1.0),
        770);
    EXPECT_EQ(
        SegmentDurationEstimator::EstimateDurationMs(QStringLiteral("こんにちは。"), QStringLiteral("ja-JP"), 1.0),
        1315);
    EXPECT_EQ(
        SegmentDurationEstimator::EstimateDurationMs(QStringLiteral("Hello world."), QStringLiteral("en-US"), 1.0),
        1100);
    EXPECT_EQ(
        SegmentDurationEstimator::EstimateDurationMs(QStringLiteral("abcd."), QStringLiteral("ko"), 1.0),
        880);

    const qint64 NormalRateDuration =
        SegmentDurationEstimator::EstimateDurationMs(QStringLiteral("你好世界你好世界。"), QStringLiteral("zh"), 1.0);
    const qint64 FasterRateDuration =
        SegmentDurationEstimator::EstimateDurationMs(QStringLiteral("你好世界你好世界。"), QStringLiteral("zh"), 2.0);
    EXPECT_EQ(NormalRateDuration, 1910);
    EXPECT_EQ(FasterRateDuration, 955);

    MaidWhisper::Domain::ReadingSegment Segment;
    Segment.Text       = QStringLiteral("This estimate should be ignored.");
    Segment.DurationMs = 4321;
    EXPECT_EQ(SegmentDurationEstimator::ResolveDurationMs(Segment, MakeSynthesisOptions()), 4321);
}

void TestGptSovitsLifecyclePolicy()
{
    const auto EnabledSchedule = GptSovitsLifecyclePolicy::BuildIdleReleaseSchedule(
        true,
        true,
        false,
        true,
        10);
    EXPECT_TRUE(EnabledSchedule.bShouldSchedule);
    EXPECT_EQ(EnabledSchedule.TimeoutMinutes, 10);
    EXPECT_EQ(EnabledSchedule.DelayMs, 10 * 60 * 1000);

    EXPECT_FALSE(GptSovitsLifecyclePolicy::BuildIdleReleaseSchedule(
        false,
        true,
        false,
        true,
        10).bShouldSchedule);
    EXPECT_FALSE(GptSovitsLifecyclePolicy::BuildIdleReleaseSchedule(
        true,
        false,
        false,
        true,
        10).bShouldSchedule);
    EXPECT_FALSE(GptSovitsLifecyclePolicy::BuildIdleReleaseSchedule(
        true,
        true,
        true,
        true,
        10).bShouldSchedule);
    EXPECT_FALSE(GptSovitsLifecyclePolicy::BuildIdleReleaseSchedule(
        true,
        true,
        false,
        false,
        10).bShouldSchedule);

    const auto MinimumSchedule = GptSovitsLifecyclePolicy::BuildIdleReleaseSchedule(
        true,
        true,
        false,
        true,
        0);
    EXPECT_EQ(MinimumSchedule.TimeoutMinutes, GptSovitsLifecyclePolicy::MinimumIdleTimeoutMinutes);
    EXPECT_EQ(MinimumSchedule.DelayMs, 60 * 1000);

    const auto MaximumSchedule = GptSovitsLifecyclePolicy::BuildIdleReleaseSchedule(
        true,
        true,
        false,
        true,
        2000);
    EXPECT_EQ(MaximumSchedule.TimeoutMinutes, GptSovitsLifecyclePolicy::MaximumIdleTimeoutMinutes);
    EXPECT_EQ(MaximumSchedule.DelayMs, 1440 * 60 * 1000);

    EXPECT_EQ(GptSovitsLifecyclePolicy::GetMaximumSynchronousShutdownWaitMs(), 6900);
}

void TestTtsHttpContract()
{
    TtsSegmentRequest Request;
    Request.RequestId = QStringLiteral("request-1");
    Request.Segment.SessionId = QStringLiteral("session-1");
    Request.Segment.SegmentId = QStringLiteral("segment-1");
    Request.Segment.Index = 2;
    Request.Segment.Text = QStringLiteral("Hello");
    Request.Options = MakeSynthesisOptions();
    Request.QueueToken = QStringLiteral("queue-1");

    const QJsonObject Root = TtsHttpContract::BuildSegmentRequestObject(Request);
    EXPECT_EQ(Root.value(QStringLiteral("contractVersion")).toInt(), 1);
    EXPECT_EQ(Root.value(QStringLiteral("requestId")).toString(), QStringLiteral("request-1"));
    EXPECT_EQ(Root.value(QStringLiteral("sessionId")).toString(), QStringLiteral("session-1"));
    EXPECT_EQ(Root.value(QStringLiteral("queueToken")).toString(), QStringLiteral("queue-1"));
    EXPECT_EQ(Root.value(QStringLiteral("segment")).toObject().value(QStringLiteral("index")).toInt(), 2);
    EXPECT_EQ(
        Root.value(QStringLiteral("synthesis")).toObject().value(QStringLiteral("synthesisRate")).toDouble(),
        1.0);

    MaidWhisper::Domain::SegmentAudio Audio;
    QString ErrorMessage;
    EXPECT_TRUE(TtsHttpContract::bTryParseSegmentAudio(
        QByteArrayLiteral(
            R"({"success":true,"sessionId":"session-1","segmentId":"segment-1","audioPath":"cache/audio.wav","durationMs":1234})"),
        &Audio,
        &ErrorMessage));
    EXPECT_EQ(Audio.SessionId, QStringLiteral("session-1"));
    EXPECT_EQ(Audio.SegmentId, QStringLiteral("segment-1"));
    EXPECT_EQ(Audio.AudioPath, QStringLiteral("cache/audio.wav"));
    EXPECT_EQ(Audio.DurationMs, 1234);

    EXPECT_FALSE(TtsHttpContract::bTryParseSegmentAudio(
        QByteArrayLiteral(R"({"success":false,"message":"Backend unavailable."})"),
        &Audio,
        &ErrorMessage));
    EXPECT_EQ(ErrorMessage, QStringLiteral("Backend unavailable."));

    EXPECT_FALSE(TtsHttpContract::bTryParseSegmentAudio(
        QByteArrayLiteral(R"({"success":true,"sessionId":"session-1","segmentId":"segment-1"})"),
        &Audio,
        &ErrorMessage));
    EXPECT_EQ(ErrorMessage, QStringLiteral("TTS response is missing audioPath."));
}

void TestTtsSynthesisIdentity()
{
    const TtsSynthesisOptions InitialOptions = MakeSynthesisOptions();
    const QString InitialIdentity = MaidWhisper::Domain::BuildTtsSynthesisIdentity(InitialOptions);

    TtsSynthesisOptions PlaybackOptions = InitialOptions;
    PlaybackOptions.PlaybackRate = 1.25;
    EXPECT_EQ(MaidWhisper::Domain::BuildTtsSynthesisIdentity(PlaybackOptions), InitialIdentity);

    TtsSynthesisOptions GenerationOptions = InitialOptions;
    GenerationOptions.SynthesisRate = 1.25;
    EXPECT_TRUE(MaidWhisper::Domain::BuildTtsSynthesisIdentity(GenerationOptions) != InitialIdentity);
}

bool bWriteEmptyFile(const QString& FilePath)
{
    QFile File(FilePath);
    return File.open(QIODevice::WriteOnly) && File.write(QByteArrayLiteral("test")) >= 0;
}

void TestModelLibraryMetadataRoundTripAndReconciliation()
{
    QTemporaryDir TemporaryDirectory;
    EXPECT_TRUE(TemporaryDirectory.isValid());
    if (!TemporaryDirectory.isValid())
    {
        return;
    }

    ModelLibraryRepository Repository(TemporaryDirectory.path());
    auto Entry = Repository.CreateCharacter(QStringLiteral("Alice"));
    EXPECT_FALSE(Entry.CharacterId.isEmpty());
    if (Entry.CharacterId.isEmpty())
    {
        return;
    }

    Entry.Metadata.DisplayName = QStringLiteral("Alice Updated");
    Entry.Metadata.Personality = QStringLiteral("Gentle and precise");
    auto& Language = Entry.Metadata.Languages[QStringLiteral("zh")];
    Language.PthModelFile  = QStringLiteral("missing.pth");
    Language.CkptModelFile = QStringLiteral("missing.ckpt");
    Language.SynthesisRate = 0.77;
    Language.Temperature   = 1.22;

    MaidWhisper::Domain::ModelToneMetadata Tone;
    Tone.ToneId       = QStringLiteral("tone-custom");
    Tone.DisplayName  = QStringLiteral("Soft");
    Tone.AudioFile    = QStringLiteral("missing.wav");
    Tone.SubtitleText = QStringLiteral("Reference text");
    Language.Tones.push_back(Tone);

    EXPECT_TRUE(Repository.SaveMetadata(Entry.Metadata));

    const QString LanguageDirectory = Repository.GetLanguageDirectoryPath(
        Entry.CharacterId,
        QStringLiteral("zh"));
    EXPECT_TRUE(bWriteEmptyFile(QDir(LanguageDirectory).filePath(QStringLiteral("alice.pth"))));
    EXPECT_TRUE(bWriteEmptyFile(QDir(LanguageDirectory).filePath(QStringLiteral("alice.ckpt"))));
    EXPECT_TRUE(bWriteEmptyFile(QDir(LanguageDirectory).filePath(QStringLiteral("soft.wav"))));

    const auto Entries = Repository.ScanCharacters();
    EXPECT_EQ(Entries.size(), static_cast<std::size_t>(1));
    if (Entries.size() != 1)
    {
        return;
    }

    const auto& ReloadedMetadata = Entries.front().Metadata;
    const auto ReloadedLanguage = ReloadedMetadata.Languages.value(QStringLiteral("zh"));
    EXPECT_EQ(ReloadedMetadata.DisplayName, QStringLiteral("Alice Updated"));
    EXPECT_EQ(ReloadedMetadata.Personality, QStringLiteral("Gentle and precise"));
    EXPECT_EQ(ReloadedLanguage.PthModelFile, QStringLiteral("alice.pth"));
    EXPECT_EQ(ReloadedLanguage.CkptModelFile, QStringLiteral("alice.ckpt"));
    EXPECT_EQ(ReloadedLanguage.SynthesisRate, 0.77);
    EXPECT_EQ(ReloadedLanguage.Temperature, 1.22);
    EXPECT_EQ(ReloadedLanguage.Tones.size(), static_cast<std::size_t>(2));
    if (ReloadedLanguage.Tones.size() == 2)
    {
        EXPECT_EQ(ReloadedLanguage.Tones[0].ToneId, QStringLiteral("tone-custom"));
        EXPECT_TRUE(ReloadedLanguage.Tones[0].AudioFile.isEmpty());
        EXPECT_EQ(ReloadedLanguage.Tones[0].SubtitleText, QStringLiteral("Reference text"));
        EXPECT_EQ(ReloadedLanguage.Tones[1].AudioFile, QStringLiteral("soft.wav"));
    }

    const auto RescannedEntries = Repository.ScanCharacters();
    EXPECT_EQ(RescannedEntries.size(), static_cast<std::size_t>(1));
    if (RescannedEntries.size() == 1)
    {
        const auto RescannedLanguage = RescannedEntries.front().Metadata.Languages.value(QStringLiteral("zh"));
        EXPECT_EQ(RescannedLanguage.PthModelFile, QStringLiteral("alice.pth"));
        EXPECT_EQ(RescannedLanguage.CkptModelFile, QStringLiteral("alice.ckpt"));
        EXPECT_EQ(RescannedLanguage.Tones.size(), static_cast<std::size_t>(2));
    }
}

void TestSettingsPreferenceSerialization()
{
    QTemporaryDir TemporaryDirectory;
    EXPECT_TRUE(TemporaryDirectory.isValid());
    if (!TemporaryDirectory.isValid())
    {
        return;
    }

    const QString SettingsPath = QDir(TemporaryDirectory.path()).filePath(QStringLiteral("settings.json"));
    const QString ProvisionPath = QDir(TemporaryDirectory.path()).filePath(QStringLiteral("provision.json"));
    const QString CredentialTarget = QStringLiteral("MaidWhisper/tests/%1").arg(
        QUuid::createUuid().toString(QUuid::WithoutBraces));
    SettingsRepository Repository(SettingsPath, CredentialTarget, ProvisionPath);

    MaidWhisper::Domain::SettingsData Settings;
    Settings.General.Hotkey                           = QStringLiteral("Win+Shift+M");
    Settings.General.BackendApiUrl                    = QStringLiteral("http://127.0.0.1:9000");
    Settings.General.TtsBackendMode                   = QStringLiteral("mock");
    Settings.General.bAutoStartBackendServer          = false;
    Settings.General.bAutoStartGptSovits              = true;
    Settings.General.GptSovitsApiUrl                  = QStringLiteral("http://127.0.0.1:9881");
    Settings.General.GptSovitsLaunchScriptPath        = QStringLiteral("C:/Tools/GPT-SoVITS/start.cmd");
    Settings.General.LyricsFontSize                   = 24;
    Settings.General.bAutoShowLyricsOnReading         = false;
    Settings.General.InterfaceLanguage                = QStringLiteral("ja-JP");
    Settings.General.LastSelectedCharacterId          = QStringLiteral("alice");
    Settings.General.BackgroundTriggerLanguageStrategy = QStringLiteral("none");
    Settings.General.PanelTriggerLanguageStrategy     = QStringLiteral("language-config-first");
    Settings.System.bStartWithWindows                 = true;
    Settings.System.bMinimizeToTrayOnClose            = false;
    Settings.System.bAlwaysOnTop                      = false;
    Settings.Reading.MaxTtsRetryCount                 = 4;
    Settings.Reading.InitialPreloadCount              = 2;
    Settings.Reading.MidReadPrefetchCount             = 5;
    Settings.Reading.bAutoSkipFailedSegments          = false;
    Settings.InputBehavior.bAutoStartReadingAfterHotkeyCapture = false;
    Settings.GptSovitsLifecycle.bReleaseWhenIdle      = true;
    Settings.GptSovitsLifecycle.IdleTimeoutMinutes    = 25;
    Settings.Update.bDoNotPromptForUpdates            = true;
    Settings.Update.SkippedReleaseVersions            = { QStringLiteral("1.0.0-beta.2") };
    Settings.PanelState.CharacterId                   = QStringLiteral("alice");
    Settings.PanelState.LanguageCode                  = QStringLiteral("ja");
    Settings.PanelState.ToneId                        = QStringLiteral("soft");
    Settings.PanelState.SplitMode                     = QStringLiteral("fine_pause");
    Settings.PanelState.PlaybackRate                  = 1.25;
    Settings.PanelState.Volume                        = 0.75;
    Settings.PanelState.bMuted                        = true;
    Settings.AiOptimize.bPersonaEnabled               = true;
    Settings.AiOptimize.PersonaCreativityLevel        = 3;
    Settings.AiOptimize.bTranslationEnabled           = true;
    Settings.AiOptimize.ChinesePreference             = QStringLiteral("simplified");
    Settings.AiOptimize.Provider                      = QStringLiteral("deepseek");
    Settings.AiOptimize.EndpointUrl                   = QStringLiteral("https://api.deepseek.com");
    Settings.AiOptimize.ModelName                     = QStringLiteral("deepseek-chat");
    Settings.AiOptimize.SystemPromptId                = QStringLiteral("reading_text_optimize");
    Settings.AiOptimize.TimeoutMs                     = 12000;

    MaidWhisper::Domain::CharacterProfile DraftCharacter;
    DraftCharacter.CharacterName = QStringLiteral("Alice");
    Settings.Characters.push_back(DraftCharacter);

    EXPECT_TRUE(Repository.Save(Settings));

    QFile SettingsFile(SettingsPath);
    EXPECT_TRUE(SettingsFile.open(QIODevice::ReadOnly | QIODevice::Text));
    if (!SettingsFile.isOpen())
    {
        return;
    }

    QJsonObject SavedRoot = QJsonDocument::fromJson(SettingsFile.readAll()).object();
    SettingsFile.close();
    EXPECT_FALSE(SavedRoot.contains(QStringLiteral("characters")));
    EXPECT_FALSE(SavedRoot.value(QStringLiteral("aiOptimize")).toObject().contains(QStringLiteral("apiKey")));

    const MaidWhisper::Domain::SettingsData Loaded = Repository.LoadOrDefault(MaidWhisper::Domain::SettingsData{});
    EXPECT_EQ(Loaded.General.Hotkey, QStringLiteral("Win+Shift+M"));
    EXPECT_EQ(Loaded.General.InterfaceLanguage, QStringLiteral("ja-JP"));
    EXPECT_EQ(Loaded.General.LastSelectedCharacterId, QStringLiteral("alice"));
    EXPECT_EQ(Loaded.General.PanelTriggerLanguageStrategy, QStringLiteral("language-config-first"));
    EXPECT_FALSE(Loaded.System.bAlwaysOnTop);
    EXPECT_EQ(Loaded.Reading.MidReadPrefetchCount, 5);
    EXPECT_FALSE(Loaded.InputBehavior.bAutoStartReadingAfterHotkeyCapture);
    EXPECT_TRUE(Loaded.GptSovitsLifecycle.bReleaseWhenIdle);
    EXPECT_EQ(Loaded.GptSovitsLifecycle.IdleTimeoutMinutes, 25);
    EXPECT_TRUE(Loaded.Update.bDoNotPromptForUpdates);
    EXPECT_EQ(Loaded.Update.SkippedReleaseVersions.size(), 1);
    EXPECT_EQ(Loaded.Update.SkippedReleaseVersions.front(), QStringLiteral("1.0.0-beta.2"));
    EXPECT_EQ(Loaded.PanelState.CharacterId, QStringLiteral("alice"));
    EXPECT_EQ(Loaded.PanelState.PlaybackRate, 1.25);
    EXPECT_EQ(Loaded.PanelState.Volume, 0.75);
    EXPECT_TRUE(Loaded.PanelState.bMuted);
    EXPECT_TRUE(Loaded.AiOptimize.bPersonaEnabled);
    EXPECT_EQ(Loaded.AiOptimize.PersonaCreativityLevel, 3);
    EXPECT_TRUE(Loaded.AiOptimize.bTranslationEnabled);
    EXPECT_EQ(Loaded.AiOptimize.Provider, QStringLiteral("deepseek"));
    EXPECT_TRUE(Loaded.Characters.empty());

    SavedRoot.insert(QStringLiteral("characters"), QJsonArray{ QJsonObject{
        { QStringLiteral("characterName"), QStringLiteral("Legacy Alice") }
    } });
    EXPECT_TRUE(SettingsFile.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
    if (!SettingsFile.isOpen())
    {
        return;
    }

    EXPECT_TRUE(SettingsFile.write(QJsonDocument(SavedRoot).toJson(QJsonDocument::Indented)) > 0);
    SettingsFile.close();

    const MaidWhisper::Domain::SettingsData LegacyLoaded = Repository.LoadOrDefault(MaidWhisper::Domain::SettingsData{});
    EXPECT_TRUE(LegacyLoaded.Characters.empty());
}
}

int main()
{
    TestReadingRestartPlanner();
    TestReadingSelectionCoordinator();
    TestReadingTextPreprocessPolicy();
    TestTextSegmenter();
    TestTextLanguageScorer();
    TestSegmentDurationEstimator();
    TestGptSovitsLifecyclePolicy();
    TestTtsHttpContract();
    TestTtsSynthesisIdentity();
    TestModelLibraryMetadataRoundTripAndReconciliation();
    TestSettingsPreferenceSerialization();

    if (FailureCount == 0)
    {
        std::cout << "MaidWhisper core tests passed.\n";
        return 0;
    }

    std::cerr << FailureCount << " MaidWhisper core test expectation(s) failed.\n";
    return 1;
}
