#pragma once

#include <QString>

namespace MaidWhisper::Domain
{
enum class BackendAvailability
{
    Unknown,
    Checking,
    Available,
    Unavailable
};

struct BackendHealthResult
{
    BackendAvailability Status         = BackendAvailability::Unknown;
    QString             BackendApiUrl;
    QString             Message;
    int                 HttpStatusCode = 0;
    int                 RequestId      = 0;
};
}
