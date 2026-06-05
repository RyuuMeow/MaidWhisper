#include "services/playback/win_audio_playback_service.h"

#include <QFile>
#include <QFileInfo>
#include <QMetaObject>

#include <algorithm>
#include <cstring>
#include <cmath>
#include <limits>
#include <vector>

namespace MaidWhisper::Services
{
namespace
{
constexpr int PlaybackTickIntervalMs = 80;
constexpr int TempoWindowMs = 40;
constexpr double MinimumTempoAdjustedSeconds = 0.08;

quint16 ReadLe16(const QByteArray& Bytes, int Offset)
{
    const auto* Data = reinterpret_cast<const unsigned char*>(Bytes.constData() + Offset);
    return static_cast<quint16>(Data[0] | (Data[1] << 8));
}

quint32 ReadLe32(const QByteArray& Bytes, int Offset)
{
    const auto* Data = reinterpret_cast<const unsigned char*>(Bytes.constData() + Offset);
    return static_cast<quint32>(Data[0] | (Data[1] << 8) | (Data[2] << 16) | (Data[3] << 24));
}

void WriteLe32(QByteArray& Bytes, int Offset, quint32 Value)
{
    if (Offset < 0 || Offset + 4 > Bytes.size())
    {
        return;
    }

    Bytes[Offset] = static_cast<char>(Value & 0xff);
    Bytes[Offset + 1] = static_cast<char>((Value >> 8) & 0xff);
    Bytes[Offset + 2] = static_cast<char>((Value >> 16) & 0xff);
    Bytes[Offset + 3] = static_cast<char>((Value >> 24) & 0xff);
}

QString FormatWaveOutError(MMRESULT Result)
{
    wchar_t Message[MAXERRORLENGTH] = {};
    if (waveOutGetErrorTextW(Result, Message, MAXERRORLENGTH) == MMSYSERR_NOERROR)
    {
        return QString::fromWCharArray(Message);
    }

    return QStringLiteral("waveOut error %1").arg(static_cast<unsigned int>(Result));
}
}

WinAudioPlaybackService::WinAudioPlaybackService(QObject* Parent)
    : AudioPlaybackInterface(Parent)
{
    PositionTimer.setInterval(PlaybackTickIntervalMs);
    connect(&PositionTimer, &QTimer::timeout, this, &WinAudioPlaybackService::HandlePlaybackTick);
}

WinAudioPlaybackService::~WinAudioPlaybackService()
{
    Stop();
}

void WinAudioPlaybackService::PlaySegment(const Domain::SegmentAudio& Audio, qint64 StartPositionMs, bool bStartPaused)
{
    Stop();

    ParsedWave Wave;
    QString ErrorMessage;
    if (!bLoadWaveFile(Audio.AudioPath, Wave, ErrorMessage))
    {
        emit DebugTrace(
            QStringLiteral("WinAudioPlaybackService rejected audio: %1 path=%2").arg(ErrorMessage, Audio.AudioPath),
            Audio.SegmentId);
        emit PlaybackErrorOccurred(Audio.SegmentId, ErrorMessage);
        return;
    }

    CurrentAudio = Audio;
    SourceWave   = std::move(Wave);
    CurrentWave  = BuildTempoAdjustedWave(SourceWave);
    AppliedTempoRate = bCanTempoAdjustWave(SourceWave) ? PlaybackRate : 1.0;
    CurrentDurationMs = Audio.DurationMs > 0
        ? Audio.DurationMs
        : DataOffsetToPosition(CurrentWave.DataSize);
    bHasCurrentAudio = true;

    if (!bOpenDevice(CurrentWave, ErrorMessage))
    {
        CloseDevice();
        bHasCurrentAudio = false;
        emit PlaybackErrorOccurred(Audio.SegmentId, ErrorMessage);
        return;
    }

    if (!bStartLoadedWave(StartPositionMs, bStartPaused, true, ErrorMessage))
    {
        CloseDevice();
        bHasCurrentAudio = false;
        emit PlaybackErrorOccurred(Audio.SegmentId, ErrorMessage);
        return;
    }
}

void WinAudioPlaybackService::Pause()
{
    if (!bHasCurrentAudio || WaveOut == nullptr || bIsPaused)
    {
        return;
    }

    HandlePlaybackTick();
    const MMRESULT Result = waveOutPause(WaveOut);
    if (Result != MMSYSERR_NOERROR)
    {
        emit PlaybackErrorOccurred(CurrentAudio.SegmentId, FormatWaveOutError(Result));
        return;
    }

    bIsPaused = true;
    PositionTimer.stop();
    emit PlaybackPaused();
}

void WinAudioPlaybackService::Resume()
{
    if (!bHasCurrentAudio || WaveOut == nullptr || !bIsPaused)
    {
        return;
    }

    const MMRESULT Result = waveOutRestart(WaveOut);
    if (Result != MMSYSERR_NOERROR)
    {
        emit PlaybackErrorOccurred(CurrentAudio.SegmentId, FormatWaveOutError(Result));
        return;
    }

    PlaybackStartPositionMs = CurrentPositionMs;
    PlaybackClock.restart();
    bIsPaused = false;
    PositionTimer.start();
    emit PlaybackResumed();
}

void WinAudioPlaybackService::Stop()
{
    const bool bShouldEmitStopped = bHasCurrentAudio || WaveOut != nullptr;
    PositionTimer.stop();
    CloseDevice();
    SourceWave = {};
    CurrentWave = {};
    CurrentAudio = {};
    CurrentPositionMs = 0;
    CurrentDurationMs = 0;
    PlaybackStartPositionMs = 0;
    AppliedTempoRate = 1.0;
    bHasCurrentAudio = false;
    bIsPaused = false;

    if (bShouldEmitStopped)
    {
        emit PlaybackStopped();
    }
}

void WinAudioPlaybackService::SeekToPosition(qint64 PositionMs)
{
    if (!bCanSeek())
    {
        return;
    }

    const bool bShouldStayPaused = bIsPaused;
    QString ErrorMessage;
    CloseDevice();
    if (!bOpenDevice(CurrentWave, ErrorMessage) || !bStartLoadedWave(PositionMs, bShouldStayPaused, false, ErrorMessage))
    {
        CloseDevice();
        emit PlaybackErrorOccurred(CurrentAudio.SegmentId, ErrorMessage);
        return;
    }

    EmitPosition(CurrentPositionMs);
}

void WinAudioPlaybackService::SeekBy(qint64 OffsetMs)
{
    SeekToPosition(CurrentPositionMs + OffsetMs);
}

void WinAudioPlaybackService::SetPlaybackRate(double NewPlaybackRate)
{
    const double PreviousPlaybackRate = PlaybackRate;
    PlaybackRate = std::clamp(NewPlaybackRate, 0.25, 4.0);
    emit DebugTrace(
        QStringLiteral("WinAudioPlaybackService playback rate set: %1")
            .arg(PlaybackRate),
        CurrentAudio.SegmentId);

    if (!bHasCurrentAudio || std::abs(PreviousPlaybackRate - PlaybackRate) < 0.005)
    {
        return;
    }

    HandlePlaybackTick();
    RestartCurrentPlaybackAt(CurrentPositionMs, bIsPaused);
}

double WinAudioPlaybackService::GetPlaybackRate() const
{
    return PlaybackRate;
}

void WinAudioPlaybackService::SetVoiceRate(double NewVoiceRate)
{
    const double PreviousVoiceRate = VoiceRate;
    VoiceRate = std::clamp(NewVoiceRate, 0.6, 1.5);
    emit DebugTrace(
        QStringLiteral("WinAudioPlaybackService voice rate set: %1")
            .arg(VoiceRate),
        CurrentAudio.SegmentId);

    if (!bHasCurrentAudio || std::abs(PreviousVoiceRate - VoiceRate) < 0.005)
    {
        return;
    }

    HandlePlaybackTick();
    RestartCurrentPlaybackAt(CurrentPositionMs, bIsPaused);
}

double WinAudioPlaybackService::GetVoiceRate() const
{
    return VoiceRate;
}

void WinAudioPlaybackService::SetVolume(double NewVolume)
{
    Volume = std::clamp(NewVolume, 0.0, 1.0);
    ApplyOutputVolume();
    emit DebugTrace(
        QStringLiteral("WinAudioPlaybackService volume set: %1 muted=%2")
            .arg(Volume)
            .arg(bMuted ? QStringLiteral("true") : QStringLiteral("false")),
        CurrentAudio.SegmentId);
}

double WinAudioPlaybackService::GetVolume() const
{
    return Volume;
}

void WinAudioPlaybackService::SetMuted(bool bNewMuted)
{
    bMuted = bNewMuted;
    ApplyOutputVolume();
    emit DebugTrace(
        QStringLiteral("WinAudioPlaybackService muted set: %1 volume=%2")
            .arg(bMuted ? QStringLiteral("true") : QStringLiteral("false"))
            .arg(Volume),
        CurrentAudio.SegmentId);
}

bool WinAudioPlaybackService::bIsMuted() const
{
    return bMuted;
}

qint64 WinAudioPlaybackService::GetCurrentPositionMs() const
{
    return CurrentPositionMs;
}

qint64 WinAudioPlaybackService::GetCurrentDurationMs() const
{
    return CurrentDurationMs > 0 ? CurrentDurationMs : 1000;
}

bool WinAudioPlaybackService::bCanSeek() const
{
    return bHasCurrentAudio && CurrentWave.DataSize > 0 && CurrentWave.Format.nAvgBytesPerSec > 0;
}

void CALLBACK WinAudioPlaybackService::HandleWaveOutCallback(
    HWAVEOUT,
    UINT Message,
    DWORD_PTR Instance,
    DWORD_PTR Param1,
    DWORD_PTR)
{
    if (Message != WOM_DONE || Instance == 0)
    {
        return;
    }

    auto* Service = reinterpret_cast<WinAudioPlaybackService*>(Instance);
    const auto* Header = reinterpret_cast<WAVEHDR*>(Param1);
    const int Generation = Header != nullptr ? static_cast<int>(Header->dwUser) : 0;
    QMetaObject::invokeMethod(Service, [Service, Generation]()
    {
        Service->HandleNativePlaybackFinished(Generation);
    }, Qt::QueuedConnection);
}

bool WinAudioPlaybackService::bLoadWaveFile(const QString& AudioPath, ParsedWave& OutWave, QString& OutError) const
{
    QFile File(AudioPath);
    if (!File.open(QIODevice::ReadOnly))
    {
        OutError = QStringLiteral("Cannot open audio file: %1").arg(QFileInfo(AudioPath).fileName());
        return false;
    }

    QByteArray Bytes = File.readAll();
    if (Bytes.size() < 44 ||
        std::memcmp(Bytes.constData(), "RIFF", 4) != 0 ||
        std::memcmp(Bytes.constData() + 8, "WAVE", 4) != 0)
    {
        OutError = QStringLiteral("Unsupported WAV file.");
        return false;
    }

    bool bHasFormatChunk = false;
    bool bHasDataChunk = false;
    WAVEFORMATEX Format = {};
    DWORD DataOffset = 0;
    DWORD DataSize = 0;

    int Offset = 12;
    while (Offset + 8 <= Bytes.size())
    {
        char ChunkId[4] = {};
        quint32 ChunkSize = 0;
        if (!bReadChunkHeader(Bytes, Offset, ChunkId, ChunkSize))
        {
            break;
        }

        const int ChunkDataOffset = Offset + 8;
        const int NextOffset = ChunkDataOffset + static_cast<int>(ChunkSize) + static_cast<int>(ChunkSize % 2);
        if (ChunkDataOffset + static_cast<int>(ChunkSize) > Bytes.size())
        {
            break;
        }

        if (std::memcmp(ChunkId, "fmt ", 4) == 0 && ChunkSize >= 16)
        {
            Format.wFormatTag = ReadLe16(Bytes, ChunkDataOffset);
            Format.nChannels = ReadLe16(Bytes, ChunkDataOffset + 2);
            Format.nSamplesPerSec = ReadLe32(Bytes, ChunkDataOffset + 4);
            Format.nAvgBytesPerSec = ReadLe32(Bytes, ChunkDataOffset + 8);
            Format.nBlockAlign = ReadLe16(Bytes, ChunkDataOffset + 12);
            Format.wBitsPerSample = ReadLe16(Bytes, ChunkDataOffset + 14);
            Format.cbSize = 0;
            bHasFormatChunk = true;
        }
        else if (std::memcmp(ChunkId, "data", 4) == 0)
        {
            DataOffset = static_cast<DWORD>(ChunkDataOffset);
            DataSize = ChunkSize;
            bHasDataChunk = true;
        }

        Offset = NextOffset;
    }

    if (!bHasFormatChunk || !bHasDataChunk)
    {
        OutError = QStringLiteral("WAV file is missing fmt or data chunk.");
        return false;
    }

    if (Format.wFormatTag != WAVE_FORMAT_PCM || Format.nBlockAlign == 0 || Format.nAvgBytesPerSec == 0)
    {
        OutError = QStringLiteral("Only PCM WAV playback is supported by native playback.");
        return false;
    }

    OutWave.FileBytes = std::move(Bytes);
    OutWave.Format = Format;
    OutWave.DataOffset = DataOffset;
    OutWave.DataSize = DataSize;
    return true;
}

bool WinAudioPlaybackService::bReadChunkHeader(const QByteArray& Bytes, int Offset, char OutId[4], quint32& OutSize) const
{
    if (Offset + 8 > Bytes.size())
    {
        return false;
    }

    std::memcpy(OutId, Bytes.constData() + Offset, 4);
    OutSize = ReadLe32(Bytes, Offset + 4);
    return true;
}

bool WinAudioPlaybackService::bOpenDevice(const ParsedWave& Wave, QString& OutError)
{
    WAVEFORMATEX PlaybackFormat = BuildPlaybackFormat(Wave);
    MMRESULT Result = waveOutOpen(
        &WaveOut,
        WAVE_MAPPER,
        &PlaybackFormat,
        reinterpret_cast<DWORD_PTR>(&WinAudioPlaybackService::HandleWaveOutCallback),
        reinterpret_cast<DWORD_PTR>(this),
        CALLBACK_FUNCTION);
    if (Result != MMSYSERR_NOERROR && VoiceRate != 1.0)
    {
        PlaybackFormat = Wave.Format;
        Result = waveOutOpen(
            &WaveOut,
            WAVE_MAPPER,
            &PlaybackFormat,
            reinterpret_cast<DWORD_PTR>(&WinAudioPlaybackService::HandleWaveOutCallback),
            reinterpret_cast<DWORD_PTR>(this),
            CALLBACK_FUNCTION);
    }

    if (Result != MMSYSERR_NOERROR)
    {
        OutError = FormatWaveOutError(Result);
        WaveOut = nullptr;
        return false;
    }

    const double AppliedVoiceRate = Wave.Format.nSamplesPerSec > 0
        ? static_cast<double>(PlaybackFormat.nSamplesPerSec) / static_cast<double>(Wave.Format.nSamplesPerSec)
        : VoiceRate;
    AppliedPlaybackRate = AppliedTempoRate * AppliedVoiceRate;
    ApplyOutputVolume();
    return true;
}

bool WinAudioPlaybackService::bStartLoadedWave(
    qint64 StartPositionMs,
    bool bStartPaused,
    bool bShouldEmitStarted,
    QString& OutError)
{
    if (WaveOut == nullptr || CurrentWave.DataSize == 0)
    {
        OutError = QStringLiteral("Native audio device is not open.");
        return false;
    }

    const qint64 RelativeDataOffset = PositionToDataOffset(StartPositionMs);
    if (RelativeDataOffset >= CurrentWave.DataSize)
    {
        OutError = QStringLiteral("Playback start position is outside audio range.");
        return false;
    }

    const DWORD AbsoluteDataOffset = CurrentWave.DataOffset + static_cast<DWORD>(RelativeDataOffset);
    const DWORD RemainingDataSize = CurrentWave.DataSize - static_cast<DWORD>(RelativeDataOffset);

    WaveHeader = {};
    WaveHeader.lpData = CurrentWave.FileBytes.data() + AbsoluteDataOffset;
    WaveHeader.dwBufferLength = RemainingDataSize;
    WaveHeader.dwUser = static_cast<DWORD_PTR>(++PlaybackGeneration);

    MMRESULT Result = waveOutPrepareHeader(WaveOut, &WaveHeader, sizeof(WAVEHDR));
    if (Result != MMSYSERR_NOERROR)
    {
        OutError = FormatWaveOutError(Result);
        return false;
    }

    bHeaderPrepared = true;

    Result = waveOutWrite(WaveOut, &WaveHeader, sizeof(WAVEHDR));
    if (Result != MMSYSERR_NOERROR)
    {
        OutError = FormatWaveOutError(Result);
        return false;
    }

    CurrentPositionMs = std::clamp(StartPositionMs, qint64(0), GetCurrentDurationMs());
    PlaybackStartPositionMs = CurrentPositionMs;
    PlaybackClock.restart();
    bIsPaused = bStartPaused;
    if (bShouldEmitStarted)
    {
        emit SegmentPlaybackStarted(CurrentAudio.SegmentId);
    }
    emit SegmentPlaybackPositionChanged(CurrentAudio.SegmentId, CurrentPositionMs);

    if (bStartPaused)
    {
        waveOutPause(WaveOut);
        emit PlaybackPaused();
        return true;
    }

    PositionTimer.start();
    return true;
}

WAVEFORMATEX WinAudioPlaybackService::BuildPlaybackFormat(const ParsedWave& Wave) const
{
    WAVEFORMATEX PlaybackFormat = Wave.Format;
    const double SafeRate = std::clamp(VoiceRate, 0.6, 1.5);
    const auto   SampleRate = static_cast<DWORD>(
        std::clamp(
            static_cast<double>(Wave.Format.nSamplesPerSec) * SafeRate,
            8000.0,
            192000.0));
    PlaybackFormat.nSamplesPerSec = SampleRate;
    PlaybackFormat.nAvgBytesPerSec = SampleRate * PlaybackFormat.nBlockAlign;
    return PlaybackFormat;
}

bool WinAudioPlaybackService::bCanTempoAdjustWave(const ParsedWave& Wave) const
{
    const double SafeTempoRate = std::clamp(PlaybackRate, 0.25, 4.0);
    const int InputFrames = Wave.Format.nBlockAlign > 0
        ? static_cast<int>(Wave.DataSize / static_cast<DWORD>(Wave.Format.nBlockAlign))
        : 0;
    return std::abs(SafeTempoRate - 1.0) >= 0.005 &&
        Wave.Format.wBitsPerSample == 16 &&
        Wave.Format.nChannels > 0 &&
        Wave.Format.nBlockAlign > 0 &&
        Wave.Format.nSamplesPerSec > 0 &&
        InputFrames > 0 &&
        static_cast<double>(InputFrames) / static_cast<double>(Wave.Format.nSamplesPerSec) >= MinimumTempoAdjustedSeconds;
}

WinAudioPlaybackService::ParsedWave WinAudioPlaybackService::BuildTempoAdjustedWave(const ParsedWave& Wave) const
{
    const double SafeTempoRate = std::clamp(PlaybackRate, 0.25, 4.0);
    if (!bCanTempoAdjustWave(Wave))
    {
        return Wave;
    }

    const int Channels = Wave.Format.nChannels;
    const int FrameBytes = Wave.Format.nBlockAlign;
    const int InputFrames = static_cast<int>(Wave.DataSize / static_cast<DWORD>(FrameBytes));

    const int WindowFrames = std::clamp(
        static_cast<int>(Wave.Format.nSamplesPerSec * TempoWindowMs / 1000),
        512,
        4096);
    const int SynthesisHopFrames = std::max(128, WindowFrames / 2);
    const double AnalysisHopFrames = static_cast<double>(SynthesisHopFrames) * SafeTempoRate;
    const int EstimatedOutputFrames = std::max(
        WindowFrames + SynthesisHopFrames,
        static_cast<int>(std::ceil(static_cast<double>(InputFrames) / SafeTempoRate)) + WindowFrames + SynthesisHopFrames);

    std::vector<double> Accumulated(static_cast<std::size_t>(EstimatedOutputFrames) * Channels, 0.0);
    std::vector<double> Weights(static_cast<std::size_t>(EstimatedOutputFrames), 0.0);
    const auto* InputSamples = reinterpret_cast<const qint16*>(Wave.FileBytes.constData() + Wave.DataOffset);

    int ChunkIndex = 0;
    while (true)
    {
        const int SourceFrame = static_cast<int>(std::lround(static_cast<double>(ChunkIndex) * AnalysisHopFrames));
        const int OutputFrame = ChunkIndex * SynthesisHopFrames;
        if (SourceFrame >= InputFrames || OutputFrame >= EstimatedOutputFrames)
        {
            break;
        }

        const int FramesToCopy = std::min(WindowFrames, InputFrames - SourceFrame);
        for (int Frame = 0; Frame < FramesToCopy; ++Frame)
        {
            const int OutFrame = OutputFrame + Frame;
            if (OutFrame >= EstimatedOutputFrames)
            {
                break;
            }

            const double Window = 0.5 - 0.5 * std::cos(
                2.0 * 3.14159265358979323846 * static_cast<double>(Frame) /
                static_cast<double>(std::max(1, WindowFrames - 1)));
            Weights[static_cast<std::size_t>(OutFrame)] += Window;

            for (int Channel = 0; Channel < Channels; ++Channel)
            {
                const std::size_t InputIndex = static_cast<std::size_t>(SourceFrame + Frame) * Channels + Channel;
                const std::size_t OutputIndex = static_cast<std::size_t>(OutFrame) * Channels + Channel;
                Accumulated[OutputIndex] += static_cast<double>(InputSamples[InputIndex]) * Window;
            }
        }

        ++ChunkIndex;
    }

    int OutputFrames = EstimatedOutputFrames;
    while (OutputFrames > 0 && Weights[static_cast<std::size_t>(OutputFrames - 1)] <= 0.0)
    {
        --OutputFrames;
    }
    if (OutputFrames <= 0)
    {
        return Wave;
    }

    QByteArray OutputPcm;
    OutputPcm.resize(OutputFrames * FrameBytes);
    auto* OutputSamples = reinterpret_cast<qint16*>(OutputPcm.data());
    for (int Frame = 0; Frame < OutputFrames; ++Frame)
    {
        const double Weight = std::max(Weights[static_cast<std::size_t>(Frame)], 0.000001);
        for (int Channel = 0; Channel < Channels; ++Channel)
        {
            const std::size_t Index = static_cast<std::size_t>(Frame) * Channels + Channel;
            const double Sample = std::clamp(
                Accumulated[Index] / Weight,
                static_cast<double>(std::numeric_limits<qint16>::min()),
                static_cast<double>(std::numeric_limits<qint16>::max()));
            OutputSamples[Index] = static_cast<qint16>(std::lround(Sample));
        }
    }

    ParsedWave AdjustedWave = Wave;
    AdjustedWave.FileBytes = Wave.FileBytes.left(static_cast<int>(Wave.DataOffset));
    AdjustedWave.FileBytes.append(OutputPcm);
    AdjustedWave.DataSize = static_cast<DWORD>(OutputPcm.size());
    WriteLe32(AdjustedWave.FileBytes, 4, static_cast<quint32>(AdjustedWave.FileBytes.size() - 8));
    WriteLe32(AdjustedWave.FileBytes, static_cast<int>(AdjustedWave.DataOffset) - 4, AdjustedWave.DataSize);
    return AdjustedWave;
}

void WinAudioPlaybackService::RestartCurrentPlaybackAt(qint64 RestartPositionMs, bool bShouldStayPaused)
{
    QString ErrorMessage;
    CloseDevice();
    CurrentWave = BuildTempoAdjustedWave(SourceWave);
    AppliedTempoRate = bCanTempoAdjustWave(SourceWave) ? PlaybackRate : 1.0;
    if (!bOpenDevice(CurrentWave, ErrorMessage) ||
        !bStartLoadedWave(RestartPositionMs, bShouldStayPaused, false, ErrorMessage))
    {
        CloseDevice();
        emit PlaybackErrorOccurred(CurrentAudio.SegmentId, ErrorMessage);
    }
}

void WinAudioPlaybackService::CloseDevice()
{
    bIsStopping = true;
    ++PlaybackGeneration;
    PositionTimer.stop();

    if (WaveOut != nullptr)
    {
        waveOutReset(WaveOut);
        if (bHeaderPrepared)
        {
            waveOutUnprepareHeader(WaveOut, &WaveHeader, sizeof(WAVEHDR));
            bHeaderPrepared = false;
        }
        waveOutClose(WaveOut);
        WaveOut = nullptr;
    }

    WaveHeader = {};
    bIsStopping = false;
}

void WinAudioPlaybackService::HandlePlaybackTick()
{
    if (!bHasCurrentAudio || bIsPaused)
    {
        return;
    }

    const qint64 ElapsedMs = PlaybackClock.isValid() ? PlaybackClock.elapsed() : 0;
    const qint64 PositionMs = std::min(
        GetCurrentDurationMs(),
        PlaybackStartPositionMs + static_cast<qint64>(static_cast<double>(ElapsedMs) * AppliedPlaybackRate));
    EmitPosition(PositionMs);
}

void WinAudioPlaybackService::HandleNativePlaybackFinished(int Generation)
{
    if (bIsStopping || !bHasCurrentAudio || Generation != PlaybackGeneration)
    {
        return;
    }

    const QString FinishedSegmentId = CurrentAudio.SegmentId;
    EmitPosition(GetCurrentDurationMs());
    PositionTimer.stop();
    CloseDevice();
    bHasCurrentAudio = false;
    bIsPaused = false;
    CurrentPositionMs = 0;
    CurrentDurationMs = 0;
    CurrentWave = {};
    CurrentAudio = {};
    emit SegmentPlaybackFinished(FinishedSegmentId);
}

void WinAudioPlaybackService::EmitPosition(qint64 PositionMs)
{
    CurrentPositionMs = std::clamp(PositionMs, qint64(0), GetCurrentDurationMs());
    emit SegmentPlaybackPositionChanged(CurrentAudio.SegmentId, CurrentPositionMs);
}

void WinAudioPlaybackService::ApplyOutputVolume()
{
    if (WaveOut == nullptr)
    {
        return;
    }

    const double EffectiveVolume = bMuted ? 0.0 : std::clamp(Volume, 0.0, 1.0);
    const DWORD  ChannelVolume   = static_cast<DWORD>(std::lround(EffectiveVolume * 0xFFFF));
    const DWORD  PackedVolume    = (ChannelVolume << 16) | ChannelVolume;
    const MMRESULT Result = waveOutSetVolume(WaveOut, PackedVolume);
    if (Result != MMSYSERR_NOERROR)
    {
        emit DebugTrace(
            QStringLiteral("WinAudioPlaybackService could not set volume: %1").arg(FormatWaveOutError(Result)),
            CurrentAudio.SegmentId);
    }
}

qint64 WinAudioPlaybackService::PositionToDataOffset(qint64 PositionMs) const
{
    if (CurrentWave.Format.nAvgBytesPerSec == 0 || CurrentWave.Format.nBlockAlign == 0)
    {
        return 0;
    }

    const qint64 SafePositionMs = std::clamp(PositionMs, qint64(0), GetCurrentDurationMs());
    const qint64 TempoAdjustedPositionMs = static_cast<qint64>(
        static_cast<double>(SafePositionMs) / std::clamp(AppliedTempoRate, 0.25, 4.0));
    qint64 DataOffset = TempoAdjustedPositionMs * CurrentWave.Format.nAvgBytesPerSec / 1000;
    DataOffset -= DataOffset % CurrentWave.Format.nBlockAlign;
    return std::clamp(DataOffset, qint64(0), static_cast<qint64>(CurrentWave.DataSize));
}

qint64 WinAudioPlaybackService::DataOffsetToPosition(DWORD DataOffset) const
{
    if (CurrentWave.Format.nAvgBytesPerSec == 0)
    {
        return 0;
    }

    const qint64 TempoAdjustedPositionMs =
        static_cast<qint64>(DataOffset) * 1000 / CurrentWave.Format.nAvgBytesPerSec;
    return static_cast<qint64>(
        static_cast<double>(TempoAdjustedPositionMs) * std::clamp(AppliedTempoRate, 0.25, 4.0));
}
}
