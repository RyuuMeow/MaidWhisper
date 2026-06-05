#pragma once

#include <QString>

#include <vector>

namespace MaidWhisper::Services
{
struct PromptTemplate
{
    QString Id;
    QString Title;
    QString Description;
    QString Version;
    QString SystemPromptResourcePath;
};

class PromptRepository final
{
public:
    static std::vector<PromptTemplate> LoadPromptTemplates(
        const QString& ManifestResourcePath = QString());
    static QString LoadSystemPromptById(
        const QString& PromptId,
        const QString& ManifestResourcePath = QString());
    static QString LoadSystemPrompt(const PromptTemplate& Template);
};
}
