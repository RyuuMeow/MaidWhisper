#include "gui/window/window_z_order.h"

#include <QWidget>

#include <windows.h>

namespace MaidWhisper::Gui
{
void WindowZOrder::RaiseWithoutActivating(QWidget& Widget)
{
    Widget.raise();

    const HWND WindowHandle = reinterpret_cast<HWND>(Widget.winId());
    if (WindowHandle == nullptr)
    {
        return;
    }

    SetWindowPos(
        WindowHandle,
        HWND_TOP,
        0,
        0,
        0,
        0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void WindowZOrder::RaiseAndActivate(QWidget& Widget)
{
    Widget.raise();
    Widget.activateWindow();

    const HWND WindowHandle = reinterpret_cast<HWND>(Widget.winId());
    if (WindowHandle == nullptr)
    {
        return;
    }

    SetWindowPos(
        WindowHandle,
        HWND_TOP,
        0,
        0,
        0,
        0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    SetForegroundWindow(WindowHandle);
}
}
