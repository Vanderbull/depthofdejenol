#include "src/ui/Theme.h"

namespace Theme {

QPalette darkPalette()
{
    QPalette p;
    p.setColor(QPalette::Window,         Color::Window);
    p.setColor(QPalette::WindowText,     Color::Text);
    p.setColor(QPalette::Base,           Color::Base);
    p.setColor(QPalette::AlternateBase,  Color::Panel);
    p.setColor(QPalette::ToolTipBase,    Color::Base);
    p.setColor(QPalette::ToolTipText,    Color::Text);
    p.setColor(QPalette::Text,           Color::Text);
    p.setColor(QPalette::Button,         Color::Panel);
    p.setColor(QPalette::ButtonText,     Color::Text);
    p.setColor(QPalette::BrightText,     Color::Danger);
    p.setColor(QPalette::Highlight,      Color::Accent);
    p.setColor(QPalette::HighlightedText, QColor(0xff, 0xff, 0xff));
    p.setColor(QPalette::Link,           Color::Accent);

    // Disabled states degrade to muted (never black-on-dark or white-on-dark).
    p.setColor(QPalette::Disabled, QPalette::WindowText, Color::Muted);
    p.setColor(QPalette::Disabled, QPalette::Text,       Color::Muted);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, Color::Muted);
    p.setColor(QPalette::Disabled, QPalette::Highlight,  Color::Border);
    p.setColor(QPalette::Disabled, QPalette::HighlightedText, Color::Muted);
    return p;
}

void applyDarkPalette(QApplication* app)
{
    if (app)
        app->setPalette(darkPalette());
}

} // namespace Theme