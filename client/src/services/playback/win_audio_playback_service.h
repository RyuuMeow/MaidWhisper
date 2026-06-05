#pragma once

#include "domain/reading/reading_session.h"
#include "services/playback/audio_playback_interface.h"

#include <QByteArray>
#include <QElapsedTimer>
#include <QTimer>

#include <Windows.h>
#include <mmsystem.h>

namespace MaidWhisper::Services
{
class WinAudioPlaybackService final : public AudioPlaybackInterface
{
    Q_OBJECT

public:
    // === Lifecycle ===
    explicit WinAudioPlaybackService(QObject* Parent = nullptr);
    ~WinAudioPlaybackService() override;

    // === Playback ===
    void PlaySegment(const Domain::SegmentAudio& Audio, qint64 StartPositionMs = 0, bool bStartPaused = false) override;
    void Pause() override;
    void Resume() override;
    void Stop() override;
    void SeekToPosition(qint64 PositionMs) override;
    void SeekBy(qint64 OffsetMs) override;
    void SetPlaybackRate(double NewPlaybackRate) override;
    double GetPlaybackRate() const override;
    void SetVoiceRate(double NewVoiceRate) override;
    double GetVoiceRate() const override;
    void SetVolume(double NewVolume) override;
    double GetVolume() const override;
    void SetMuted(bool bNewMuted) override;
    bool bIsMuted() const override;
    qint64 GetCurrentPositionMs() const override;
    qint64 GetCurrentDurationMs() const override;
    bool bCanSeek() const override;

private:
    struct ParsedWave
    {
        QByteArray   FileBytes;
        WAVEFORMATEX Format = {};
        DWORD        DataOffset = 0;
        DWORD        DataSize = 0;
    };

    // === WaveOut Callback ===
    static void CALLBACK HandleWaveOutCallback(
        HWAVEOUT WaveOut,
        UINT Message,
        DWORD_PTR Instance,
        DWORD_PTR Param1,
        DWORD_PTR Param2);

    // === Loading ===
    bool bLoadWaveFile(const QString& AudioPath, ParsedWave& OutWave, QString& OutError) const;
    bool bReadChunkHeader(const QByteArray& Bytes, int Offset, char OutId[4], quint32& OutSize) const;

    // === Playback Helpers ===
    bool bOpenDevice(const ParsedWave& Wave, QString& OutError);
    bool bStartLoadedWave(qint64 StartPositionMs, bool bStartPaused, bool bShouldEmitStarted, QString& OutError);
    WAVEFORMATEX BuildPlaybackFormat(const ParsedWave& Wave) const;
    bool bCanTempoAdjustWave(const ParsedWave& Wave) const;
    ParsedWave BuildTempoAdjustedWave(const ParsedWave& Wave) const;
    void RestartCurrentPlaybackAt(qint64 RestartPositionMs, bool bShouldStayPaused);
    void CloseDevice();
    void HandlePlaybackTick();
    void HandleNativePlaybackFinished(int Generation);
    void EmitPosition(qint64 PositionMs);
    void ApplyOutputVolume();
    qint64 PositionToDataOffset(qint64 PositionMs) const;
    qint64 DataOffsetToPosition(DWORD DataOffset) const;

    // === State ===
    QTimer               PositionTimer;
    Domain::SegmentAudio CurrentAudio;
    ParsedWave           SourceWave;
    ParsedWave           CurrentWave;
    HWAVEOUT             WaveOut = nullptr;
    WAVEHDR              WaveHeader = {};
    qint64               CurrentPositionMs = 0;
    qint64               CurrentDurationMs = 0;
    qint64               PlaybackStartPositionMs = 0;
    QElapsedTimer        PlaybackClock;
    double               PlaybackRate = 1.0;
    double               VoiceRate = 1.0;
    double               AppliedTempoRate = 1.0;
    double               AppliedPlaybackRate = 1.0;
    double               Volume = 1.0;
    int                  PlaybackGeneration = 0;
    bool                 bHasCurrentAudio = false;
    bool                 bIsPaused = false;
    bool                 bIsStopping = false;
    bool                 bHeaderPrepared = false;
    bool                 bMuted = false;
};
}
