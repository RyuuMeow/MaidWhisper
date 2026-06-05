#include "services/system/application_translator.h"

#include <QApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

namespace MaidWhisper::Services
{
namespace
{
QString NormalizeInterfaceLanguage(const QString& InterfaceLanguage)
{
    const QString NormalizedLanguage = InterfaceLanguage.trimmed().toLower();
    if (NormalizedLanguage == QStringLiteral("zh-tw") || NormalizedLanguage == QStringLiteral("zh_tw"))
    {
        return QStringLiteral("zh-TW");
    }

    if (NormalizedLanguage == QStringLiteral("zh-cn") || NormalizedLanguage == QStringLiteral("zh_cn"))
    {
        return QStringLiteral("zh-CN");
    }

    if (NormalizedLanguage.startsWith(QStringLiteral("ja")))
    {
        return QStringLiteral("ja");
    }

    return QStringLiteral("en");
}
}

bool ApplicationTranslator::Install(QApplication& App, const QString& InterfaceLanguage)
{
    LastError.clear();
    Translations.clear();

    const QString Language = NormalizeInterfaceLanguage(InterfaceLanguage);
    if (Language == QStringLiteral("en"))
    {
        return true;
    }

    QFile File(QStringLiteral(":/i18n/%1.json").arg(Language));
    if (!File.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        LastError = QStringLiteral("Failed to open interface translation resource: %1").arg(File.fileName());
        return false;
    }

    QJsonParseError ParseError;
    const QJsonDocument Document = QJsonDocument::fromJson(File.readAll(), &ParseError);
    if (ParseError.error != QJsonParseError::NoError || !Document.isObject())
    {
        LastError = QStringLiteral("Interface translation JSON is invalid: %1").arg(ParseError.errorString());
        return false;
    }

    const QJsonObject TranslationObject = Document.object().value(QStringLiteral("translations")).toObject();
    for (auto Iterator = TranslationObject.constBegin(); Iterator != TranslationObject.constEnd(); ++Iterator)
    {
        if (Iterator.value().isString())
        {
            Translations.insert(Iterator.key(), Iterator.value().toString());
        }
    }

    App.installTranslator(this);
    return true;
}

QString ApplicationTranslator::translate(
    const char* /*Context*/,
    const char* SourceText,
    const char* /*Disambiguation*/,
    int /*Number*/) const
{
    if (SourceText == nullptr)
    {
        return {};
    }

    return Translations.value(QString::fromUtf8(SourceText));
}

QString ApplicationTranslator::GetLastError() const
{
    return LastError;
}
}
