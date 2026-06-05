#pragma once

#include <QString>

#include <vector>

namespace MaidWhisper::Services
{
struct PersonaCreativityLevel
{
    int     Value       = 1;
    QString Id;
    QString Label;
    QString Description;
    QString SystemPromptId;
    double  Temperature = 0.2;
};

class PersonaCreativityRepository final
{
public:
    static std::vector<PersonaCreativityLevel> LoadLevels(
        const QString& ResourcePath = QString());
    static PersonaCreativityLevel ResolveLevel(
        int Value,
        const QString& ResourcePath = QString());
};
}
