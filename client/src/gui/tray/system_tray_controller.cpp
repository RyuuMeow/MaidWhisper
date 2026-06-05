#include "gui/tray/system_tray_controller.h"

#include <QAction>
#include <QIcon>
#include <QMenu>
#include <QSystemTrayIcon>

namespace MaidWhisper::Gui
{
SystemTrayController::SystemTrayController(QObject* Parent)
    : QObject(Parent)
    , Menu(std::make_unique<QMenu>())
    , TrayIcon(new QSystemTrayIcon(this))
{
    TrayIcon->setIcon(QIcon(QStringLiteral(":/icons/MaidWhisperIcon.ico")));
    TrayIcon->setToolTip(QStringLiteral("MaidWhisper"));

    GptSovitsStatusAction  = Menu->addAction(tr("GPT-SoVITS: Disabled"));
    LoadGptSovitsAction    = Menu->addAction(tr("Load GPT-SoVITS"));
    ReleaseGptSovitsAction = Menu->addAction(tr("Release GPT-SoVITS"));
    GptSovitsStatusAction->setEnabled(false);
    LoadGptSovitsAction->setEnabled(false);
    ReleaseGptSovitsAction->setEnabled(false);
    Menu->addSeparator();

    QAction* ShowControlPanelAction = Menu->addAction(tr("Control panel"));
    QAction* SettingsAction         = Menu->addAction(tr("Settings"));
    Menu->addSeparator();
    QAction* QuitAction             = Menu->addAction(tr("Quit"));

    TrayIcon->setContextMenu(Menu.get());
    connect(LoadGptSovitsAction, &QAction::triggered, this, &SystemTrayController::LoadGptSovitsRequested);
    connect(ReleaseGptSovitsAction, &QAction::triggered, this, &SystemTrayController::ReleaseGptSovitsRequested);
    connect(ShowControlPanelAction, &QAction::triggered, this, &SystemTrayController::ShowControlPanelRequested);
    connect(SettingsAction, &QAction::triggered, this, &SystemTrayController::SettingsRequested);
    connect(QuitAction, &QAction::triggered, this, &SystemTrayController::QuitRequested);
    connect(TrayIcon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason Reason)
    {
        if (Reason == QSystemTrayIcon::DoubleClick)
        {
            emit ShowControlPanelRequested();
        }
    });

    TrayIcon->show();
}

SystemTrayController::~SystemTrayController() = default;

bool SystemTrayController::bIsAvailable() const
{
    return QSystemTrayIcon::isSystemTrayAvailable();
}

void SystemTrayController::SetGptSovitsStatus(const QString& StatusText, bool bCanLoad, bool bCanRelease)
{
    if (GptSovitsStatusAction != nullptr)
    {
        GptSovitsStatusAction->setText(StatusText);
    }
    if (LoadGptSovitsAction != nullptr)
    {
        LoadGptSovitsAction->setEnabled(bCanLoad);
    }
    if (ReleaseGptSovitsAction != nullptr)
    {
        ReleaseGptSovitsAction->setEnabled(bCanRelease);
    }
}
}
