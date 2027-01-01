#include <QApplication>
#include <QFontDatabase>
#include <QScreen>
#include <QMessageBox>
#include <QDebug>
#include <QFile>
#include <QTextStream>
#include <QFileDialog>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFileInfo>
#include <QDateTime>
#include <algorithm>
#include <QPainter>
#include <QLabel>
#include <QGroupBox>
#include <QPushButton>
#include <QPixmap>
#include <QSize>
#include <QList>
#include <QPair>
#include <QObject>
#include <QWidget>

#include "src/ui/Theme.h"
#include "core/Logger.h"
#include "src/ui/BlackLandsStyle.h"
#include "src/loadingscreen/LoadingScreen.h"
#include "src/storyDialog.h"
#include "src/dungeon_dialog/DungeonDialog.h"
#include "src/mainMenu.h"
#include "src/theCity.h"
#include "src/core/gameStateManager.h"
#include <QKeyEvent>
#include <QTimer>
#include <QWidget>
#ifdef ENABLE_DEBUG_TOOLS
#include "playtest/PlaytestConsole.h"
#include "playtest/PlaytestOverlay.h"
#include <QShortcut>
#endif

// Debug/cheat: app-wide Ctrl+Shift+G grants 10000 party gold. An app-level
// event filter sees/consumes the key before any window, so it works in the
// city, dungeon, store and dialogs (including over the automap, which swallows
// non-Escape keys). Deferred QMessageBox avoids a nested event loop in the filter.
class DebugCheatFilter : public QObject {
public:
    bool eventFilter(QObject *obj, QEvent *ev) override {
        if (ev->type() == QEvent::KeyPress) {
            const auto *ke = static_cast<QKeyEvent *>(ev);
            if (ke->modifiers() == (Qt::CTRL | Qt::SHIFT) && ke->key() == Qt::Key_G) {
                gameStateManager::instance()->addGold(10000);
                const int gold = gameStateManager::instance()->getGold();
                qInfo().noquote() << "[debug] +10000 gold ->" << gold;
                // Anchor the feedback to the window you're in (not a free
                // top-level), so dismissing it returns to that window instead
                // of dropping to the root main menu.
                QWidget *parent = QApplication::focusWidget()
                    ? QApplication::focusWidget()->window()
                    : nullptr;
                if (!parent) parent = QApplication::activeWindow();
                QTimer::singleShot(0, parent, [parent, gold] {
                    QMessageBox::information(parent, "Debug Cheat",
                        QString("Granted 10000 gold.\nParty gold: %1").arg(gold));
                });
                return true; // consume: no window/widget acts on it
            }
        }
        return QObject::eventFilter(obj, ev);
    }
};

// Bundle Liberation Sans (metric-compatible with Arial) under the Arial family
// so the font is available on Linux/Windows and selectable in the font dialog.
static void loadBundledFonts()
{
    const QStringList fonts = {
        ":/resources/fonts/Arial-Regular.ttf",
        ":/resources/fonts/Arial-Bold.ttf",
        ":/resources/fonts/Arial-Italic.ttf",
        ":/resources/fonts/Arial-BoldItalic.ttf",
        ":/resources/fonts/Courier-Regular.ttf",
        ":/resources/fonts/Courier-Bold.ttf",
        ":/resources/fonts/Courier-Italic.ttf",
        ":/resources/fonts/Courier-BoldItalic.ttf",
    };
    for (const QString& f : fonts) {
        if (QFontDatabase::addApplicationFont(f) < 0)
            qWarning() << "Failed to load bundled font" << f;
    }
}

int main(int argc, char *argv[]) {
    QString platform = "xcb"; // default for normal run
    qputenv("QT_QPA_PLATFORM", qPrintable(platform));
    QApplication a(argc, argv);

    // Route all Qt terminal output to logs/blacklands.log. ECS code adds
    // entity/component context through logEcs().
    const QString logDir = qEnvironmentVariable("BLACKLANDS_LOG_DIR");
    const QString levelName = qEnvironmentVariable("BLACKLANDS_LOG_LEVEL");
    Logger::Level minLevel = Logger::Level::Debug;
    if (levelName == "info")
        minLevel = Logger::Level::Info;
    else if (levelName == "warning")
        minLevel = Logger::Level::Warning;
    else if (levelName == "error")
        minLevel = Logger::Level::Error;
    else if (levelName == "off")
        minLevel = Logger::Level::Off;

    Logger::instance().init(logDir.isEmpty() ? QString("logs") : logDir,
                           "blacklands.log", minLevel);
    qInfo().noquote() << "[startup] blacklands" << qApp->applicationFilePath();

    // Make the bundled Arial family available before any UI/font dialog opens.
    loadBundledFonts();

    // Global theme: palette-driven base + QStyle tweaks. QSS is reserved for
    // isolated local widget tweaks, not the global base.
    QApplication::setStyle(new BlackLandsStyle());
    Theme::applyDarkPalette(&a);

    // Layout probe: build the real DungeonDialog through the normal xcb path,
    // show it, and dump the on-screen geometry of every action button. Used to
    // verify the button grid against what the user actually sees.
    if (a.arguments().contains("--probe-dungeon")) {
        LoadingScreen loadingScreen;
        loadingScreen.exec();
        // Reproduce the REAL style inheritance: in the game DungeonDialog is a
        // child of theCity, a child of GameMenu, and GameMenu applies
        // MainMenu.qss. The sheet must sit on an ANCESTOR, not on the dialog
        // itself, or the dialog's own override would be replaced instead of
        // layered on top. Without this the probe renders plain 32px buttons and
        // misses what the player sees.
        QWidget styleHost;
        {
            QFile qss(":/src/qss/MainMenu.qss");
            if (qss.open(QFile::ReadOnly | QFile::Text))
                styleHost.setStyleSheet(QString::fromUtf8(qss.readAll()));
        }
        styleHost.show();
        DungeonDialog dlg(&styleHost);
        dlg.show();
        // Probe at several sizes: the default resize, the declared minimum
        // (900x640), and the size the user's screen actually gives it.
        QList<QSize> sizes = {QSize(1280, 800), QSize(900, 640), QSize(1636, 1070)};
        for (const QSize& sz : sizes) {
            dlg.resize(sz);
            for (int i = 0; i < 40; ++i) QApplication::processEvents();
            qInfo() << "=== DUNGEON PROBE" << sz << "===";
            qInfo() << "actual dialog size:" << dlg.size();
            QWidget* sidebar = dlg.findChild<QWidget*>("dungeonSidebar");
            if (!sidebar) { qInfo() << "no sidebar!"; continue; }
            qInfo() << "sidebar:" << sidebar->geometry();
            QList<QWidget*> kids = sidebar->findChildren<QWidget*>(
                QString(), Qt::FindDirectChildrenOnly);
            QList<QPair<QString,QRect>> rects;
            for (QWidget* w : kids) {
                if (!w->isVisible() || w->geometry().isEmpty()) continue;
                const QRect r = w->geometry();
                QString label = w->objectName().isEmpty()
                    ? QString(w->metaObject()->className()) : w->objectName();
                if (auto* gb = qobject_cast<QGroupBox*>(w)) label += "(" + gb->title() + ")";
                if (auto* btn = qobject_cast<QPushButton*>(w)) label += "(" + btn->text() + ")";
                if (auto* lbl = qobject_cast<QLabel*>(w)) label += "(" + lbl->text().left(20) + ")";
                rects.append({label, r});
                qInfo().noquote() << QString("  %1  geo=%2,%3 %4x%5  bottom=%6")
                    .arg(label, -40)
                    .arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height())
                    .arg(r.y() + r.height());
            }
            int overlaps = 0;
            for (int i = 0; i < rects.size(); ++i)
                for (int j = i + 1; j < rects.size(); ++j)
                    if (rects[i].second.intersects(rects[j].second)) {
                        ++overlaps;
                        qInfo().noquote() << QString("  OVERLAP: %1 <-> %2")
                            .arg(rects[i].first, rects[j].first);
                    }
            qInfo() << "sidebar direct-child overlaps:" << overlaps;
            int bottom = 0;
            for (auto& p : rects) bottom = qMax(bottom, p.second.bottom());
            qInfo() << "sidebar height:" << sidebar->height()
                    << "content bottom:" << bottom
                    << (bottom > sidebar->height() ? "  <<< CONTENT OVERFLOWS" : "");
            qInfo() << "=== END PROBE" << sz << "===";
            dlg.grab().save(QString("/tmp/probe_%1x%2.png").arg(sz.width()).arg(sz.height()));
        }
        dlg.resize(1280, 800);
        for (int i = 0; i < 40; ++i) QApplication::processEvents();
        dlg.grab().save("/tmp/dungeon_probe.png");
        qInfo() << "saved grab to /tmp/dungeon_probe.png";
        return 0;
    }

    // Menu probe: build the real GameMenu and report whether its background
    // pixmap loaded. Verifies the introtitle.png copy into DESTDIR.
    if (a.arguments().contains("--probe-menu")) {
        GameMenu w;
        w.resize(1280, 800);
        w.show();
        for (int i = 0; i < 40; ++i) QApplication::processEvents();
        const QString p = QDir::cleanPath(qApp->applicationDirPath() + "/introtitle.png");
        QPixmap probe;
        qInfo() << "=== MENU PROBE ===";
        qInfo() << "applicationDirPath:" << qApp->applicationDirPath();
        qInfo() << "introtitle path:" << p << "exists:" << QFile::exists(p);
        qInfo() << "loads as pixmap:" << probe.load(p)
                << "size:" << probe.size();
        w.grab().save("/tmp/menu_probe.png");
        qInfo() << "saved grab to /tmp/menu_probe.png";
        qInfo() << "=== END MENU PROBE ===";
        return 0;
    }

    // Initial sequence
    LoadingScreen loadingScreen;
    loadingScreen.exec();

    storyDialog story;
    story.exec();

    GameMenu w;
    w.show();

    // Install the debug/cheat for the app's lifetime (menu + every game window).
    static DebugCheatFilter cheatFilter;
    qApp->installEventFilter(&cheatFilter);

#ifdef ENABLE_DEBUG_TOOLS
    // Human playtest console: Ctrl+Shift+Y toggles it app-wide (debug builds only).
    PlaytestConsole *playtestConsole = nullptr;
    auto *toggleShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+Y")), qApp);
    toggleShortcut->setContext(Qt::ApplicationShortcut);
    QObject::connect(toggleShortcut, &QShortcut::activated, [playtestConsole]() mutable {
        if (!playtestConsole) playtestConsole = new PlaytestConsole(nullptr);
        if (playtestConsole->isVisible()) playtestConsole->hide();
        else playtestConsole->show();
    });

    // In-game overlay hotkey: Ctrl+Shift+O toggles the quest/gold overlay (debug only).
    auto *overlayShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+O")), qApp);
    overlayShortcut->setContext(Qt::ApplicationShortcut);
    QObject::connect(overlayShortcut, &QShortcut::activated, [] { PlaytestOverlay::toggle(); });
#endif

    return a.exec();
}
