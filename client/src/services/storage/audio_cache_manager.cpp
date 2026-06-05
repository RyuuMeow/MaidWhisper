#include "services/storage/audio_cache_manager.h"

#include <QDir>
#include <QDirIterator>

#include <utility>

namespace MaidWhisper::Services
{
AudioCacheManager::AudioCacheManager(QString InCachePath)
    : CachePath(std::move(InCachePath))
{
}

QString AudioCacheManager::GetCachePath() const
{
    return CachePath;
}

qint64 AudioCacheManager::CalculateCacheSizeBytes() const
{
    qint64 TotalBytes = 0;
    QDirIterator Iterator(CachePath, QDir::Files, QDirIterator::Subdirectories);
    while (Iterator.hasNext())
    {
        Iterator.next();
        TotalBytes += Iterator.fileInfo().size();
    }
    return TotalBytes;
}

AudioCacheClearResult AudioCacheManager::ClearGeneratedAudioCache() const
{
    QDir CacheDirectory(CachePath);
    const bool bClearFailed = CacheDirectory.exists() && !CacheDirectory.removeRecursively();

    QString ErrorMessage;
    if (!EnsureCacheDirectories(&ErrorMessage))
    {
        return AudioCacheClearResult { false, ErrorMessage };
    }

    if (bClearFailed)
    {
        return AudioCacheClearResult {
            false,
            QStringLiteral("Failed to clear generated audio cache. Some files may still be in use."),
        };
    }

    return AudioCacheClearResult { true, QStringLiteral("Generated audio cache cleared.") };
}

bool AudioCacheManager::EnsureCacheDirectories(QString* ErrorMessage) const
{
    QDir CacheDirectory(CachePath);
    if (!CacheDirectory.exists() && !CacheDirectory.mkpath(QStringLiteral(".")))
    {
        if (ErrorMessage != nullptr)
        {
            *ErrorMessage = QStringLiteral("Failed to create audio cache directory: %1").arg(CachePath);
        }
        return false;
    }

    if (!CacheDirectory.mkpath(QStringLiteral("requests")))
    {
        if (ErrorMessage != nullptr)
        {
            *ErrorMessage = QStringLiteral("Failed to create audio cache request directory: %1")
                .arg(CacheDirectory.filePath(QStringLiteral("requests")));
        }
        return false;
    }

    return true;
}
}
