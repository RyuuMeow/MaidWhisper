#pragma once

class QWidget;

namespace MaidWhisper::Gui
{
class WindowZOrder final
{
public:
    static void RaiseWithoutActivating(QWidget& Widget);
    static void RaiseAndActivate(QWidget& Widget);
};
}
