#pragma once

#include <QString>

namespace MaidWhisper::Services
{
struct AudioCacheClearResult
{
    bool    bSucceeded = false;
    QString Message;
};

class AudioCacheManager
{
public:
    explicit AudioCacheManager(QString InCachePath);

    QString GetCachePath() const;
    qint64 CalculateCacheSizeBytes() const;
    AudioCacheClearResult ClearGeneratedAudioCache() const;
    bool EnsureCacheDirectories(QString* ErrorMessage = nullptr) const;

private:
    QString CachePath;
};
}
