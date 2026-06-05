#pragma once

#include <QObject>

#include <QString>

#include <memory>

class QAction;
class QMenu;
class QSystemTrayIcon;

namespace MaidWhisper::Gui
{
class SystemTrayController final : public QObject
{
    Q_OBJECT

public:
    explicit SystemTrayController(QObject* Parent = nullptr);
    ~SystemTrayController() override;

    bool bIsAvailable() const;
    void SetGptSovitsStatus(const QString& StatusText, bool bCanLoad, bool bCanRelease);

signals:
    void ShowControlPanelRequested();
    void SettingsRequested();
    void LoadGptSovitsRequested();
    void ReleaseGptSovitsRequested();
    void QuitRequested();

private:
    std::unique_ptr<QMenu> Menu;
    QSystemTrayIcon*       TrayIcon = nullptr;
    QAction*               GptSovitsStatusAction = nullptr;
    QAction*               LoadGptSovitsAction = nullptr;
    QAction*               ReleaseGptSovitsAction = nullptr;
};
}
