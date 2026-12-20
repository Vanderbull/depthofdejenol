#ifndef PLAYTESTOVERLAY_H
#define PLAYTESTOVERLAY_H

#include <QWidget>

// Small always-on-top overlay showing live quest progress + party gold (debug).
class PlaytestOverlay : public QWidget {
    Q_OBJECT
public:
    explicit PlaytestOverlay(QWidget *parent = nullptr);
    // Create on first use, then show/hide. Returns true if visible after.
    static bool toggle();
private:
    void refresh();
    class QLabel *m_label = nullptr;
    static PlaytestOverlay *s_instance;
};

#endif // PLAYTESTOVERLAY_H