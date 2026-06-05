#pragma once

#include "domain/reading/reading_session.h"
#include "domain/tts/tts_request.h"

#include <QObject>
#include <QString>

namespace MaidWhisper::Services
{
class TtsClientInterface : public QObject
{
    Q_OBJECT

public:
    // === Lifecycle ===
    explicit TtsClientInterface(QObject* Parent = nullptr)
        : QObject(Parent)
    {
    }

    ~TtsClientInterface() override = default;

    // === Requests ===
    virtual void RequestSegment(const Domain::TtsSegmentRequest& Request) = 0;
    virtual void CancelSegment(const QString& SessionId, const QString& SegmentId)
    {
        Q_UNUSED(SessionId);
        Q_UNUSED(SegmentId);
    }

    virtual void CancelSession(const QString& SessionId)
    {
        Q_UNUSED(SessionId);
    }

    virtual void CancelQueueToken(
        const QString& SessionId,
        const QString& QueueToken,
        const QString& BackendApiUrl)
    {
        Q_UNUSED(SessionId);
        Q_UNUSED(QueueToken);
        Q_UNUSED(BackendApiUrl);
    }

    virtual void CancelAll()
    {
    }

signals:
    void SegmentSynthesisStarted(const QString& SessionId, const QString& SegmentId);
    void SegmentSynthesized(const MaidWhisper::Domain::SegmentAudio& Audio);
    void SegmentSynthesisFailed(const QString& SessionId, const QString& SegmentId, const QString& Message);
    void DebugTrace(const QString& Message, const QString& ContextId);
};
}
