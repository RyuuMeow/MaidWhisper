#pragma once

#include "domain/reading/reading_session.h"
#include "domain/tts/tts_request.h"
#include "services/tts/tts_client_interface.h"

#include <QSet>
#include <QString>

namespace MaidWhisper::Services
{
class MockTtsClient final : public TtsClientInterface
{
    Q_OBJECT

public:
    // === Lifecycle ===
    explicit MockTtsClient(QObject* Parent = nullptr);

    // === Requests ===
    void RequestSegment(const Domain::TtsSegmentRequest& Request) override;
    void CancelSegment(const QString& SessionId, const QString& SegmentId) override;
    void CancelSession(const QString& SessionId) override;
    void CancelQueueToken(
        const QString& SessionId,
        const QString& QueueToken,
        const QString& BackendApiUrl) override;
    void CancelAll() override;

private:
    // === Timing ===
    static int BuildDelayMs(const Domain::ReadingSegment& Segment);

    // === State ===
    QSet<QString> PendingRequestIds;
};
}
