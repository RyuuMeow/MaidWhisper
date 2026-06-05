#pragma once

#include <QHash>
#include <QString>
#include <QTranslator>

class QApplication;

namespace MaidWhisper::Services
{
class ApplicationTranslator final : public QTranslator
{
public:
    bool Install(QApplication& App, const QString& InterfaceLanguage);
    QString translate(
        const char* Context,
        const char* SourceText,
        const char* Disambiguation = nullptr,
        int Number = -1) const override;

    QString GetLastError() const;

private:
    QHash<QString, QString> Translations;
    QString                 LastError;
};
}
