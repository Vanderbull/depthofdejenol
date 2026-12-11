#pragma once
#include <QDialog>
#include <QSize>
#include <QEvent>
#include <QObject>
#include <QTimer>
#include <QScreen>
#include <QGuiApplication>

namespace cityDialogSize {

// True fullscreen for a city sub-window. A QDialog must be a Qt::Window
// top-level for WindowFullScreen to be real fullscreen (a Qt::Dialog only gets
// a "fullscreen window"); this mirrors DungeonDialog::scaleGeometry and is
// applied on show (deferred so the window has mapped first).
struct FullscreenOnShow : public QObject
{
    explicit FullscreenOnShow(QObject *parent = nullptr) : QObject(parent) {}
    bool done = false;

    bool eventFilter(QObject *watched, QEvent *e) override
    {
        if (e->type() == QEvent::Show && !done) {
            done = true;
            QTimer::singleShot(0, watched, [watched] {
                auto *d = qobject_cast<QDialog *>(watched);
                if (!d || !d->isVisible()) return;
                QScreen *scr = d->screen() ? d->screen() : QGuiApplication::primaryScreen();
                if (!scr) return;
                const QRect av = scr->availableGeometry();
                if (av.isEmpty()) return;
                d->setGeometry(av);
                d->setWindowState(d->windowState() | Qt::WindowFullScreen);
            });
        }
        return false;
    }
};

} // namespace cityDialogSize

// Canonical behaviour for every city sub-window: a uniform size floor, made a
// top-level Qt::Window (so fullscreen is true fullscreen), and fullscreen on
// show so all entities/content are visible.
inline void applyCityDialogSize(QDialog *d)
{
    d->setWindowFlags(Qt::Window | Qt::WindowTitleHint | Qt::WindowSystemMenuHint |
                      Qt::WindowCloseButtonHint | Qt::WindowMinimizeButtonHint);
    d->setMinimumSize(QSize(960, 740));
    d->resize(QSize(960, 740));
    d->installEventFilter(new cityDialogSize::FullscreenOnShow(d));
}
