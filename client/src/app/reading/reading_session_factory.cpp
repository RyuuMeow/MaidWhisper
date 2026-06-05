#include "app/reading/reading_session_factory.h"

#include <QUuid>

#include <cstddef>

namespace MaidWhisper::App
{
Domain::ReadingSession ReadingSessionFactory::CreateFromText(const QString& Text, Parser::SegmentationLevel Level)
{
    const std::vector<QString> SegmentTexts = Parser::TextSegmenter::Split(Text, Level);
    return CreateFromSegments(Text, SegmentTexts);
}

Domain::ReadingSession ReadingSessionFactory::CreateFromSegments(const QString& Text, const std::vector<QString>& SegmentTexts)
{
    Domain::ReadingSession Session;
    Session.SessionId  = QUuid::createUuid().toString(QUuid::WithoutBraces);
    Session.SourceText = Text;
    Session.Status     = Domain::PlaybackStatus::Segmenting;

    Session.Segments.reserve(SegmentTexts.size());

    for (int SegmentIndex = 0; SegmentIndex < static_cast<int>(SegmentTexts.size()); ++SegmentIndex)
    {
        Domain::ReadingSegment Segment;
        Segment.SessionId = Session.SessionId;
        Segment.SegmentId = BuildSegmentId(SegmentIndex);
        Segment.Index     = SegmentIndex;
        Segment.Text      = SegmentTexts[static_cast<std::size_t>(SegmentIndex)];
        Segment.Status    = Domain::SegmentStatus::Pending;

        Session.Segments.push_back(Segment);
    }

    Session.Status = Session.Segments.empty() ? Domain::PlaybackStatus::Idle : Domain::PlaybackStatus::Buffering;
    return Session;
}

QString ReadingSessionFactory::BuildSegmentId(int SegmentIndex)
{
    return QStringLiteral("seg-%1").arg(SegmentIndex, 6, 10, QLatin1Char('0'));
}
}
