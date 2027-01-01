#include "core/Logger.h"
#include "ecs/EconomyEcs.h"

#include <QDebug>
#include <QFile>
#include <QTemporaryDir>
#include <QString>

#include <cstdio>

static bool contains(const QString& haystack, const QString& needle)
{
    return haystack.contains(needle);
}

static QString readFile(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return QString::fromUtf8(file.readAll());
}

int main()
{
    QTemporaryDir dir;
    if (!dir.isValid()) {
        std::fprintf(stderr, "FAIL: temporary directory\n");
        return 2;
    }

    Logger::instance().init(dir.path(), "test.log", Logger::Level::Debug);
    if (!Logger::instance().isOpen()) {
        std::fprintf(stderr, "FAIL: logger not open\n");
        std::fprintf(stderr, "  %s\n", qPrintable(Logger::instance().lastError()));
        return 3;
    }

    Logger::instance().debug("debug marker");
    Logger::instance().info("info marker");
    Logger::instance().warning("warning marker");
    Logger::instance().critical("critical marker");
    Logger::instance().logEcs(42, "Gold", "withdraw 5 bank 100 -> 95",
                             Logger::Level::Debug, "TestEcs");

    // Exercise the real ECS write path through the logger.
    Party party;
    party.members.resize(2);
    party.members[0].gold = 100;
    party.members[0].M579B = 50;
    party.members[1].gold = 7;
    party.members[1].M579B = 0;
    if (!EconomyEcs::instance().loadFromParty(party)
        || !EconomyEcs::instance().depositGold(0, 30)) {
        std::fprintf(stderr, "FAIL: ECS setup for logger test\n");
        return 4;
    }

    qDebug() << "qt routed marker";
    qWarning() << "qt warning marker";

    const QString text = readFile(dir.filePath("test.log"));
    bool ok = true;
    auto check = [&](bool condition, const char* what) {
        if (!condition) {
            std::fprintf(stderr, "FAIL: %s\n", what);
            ok = false;
        }
    };
    check(contains(text, "debug marker"), "explicit debug line");
    check(contains(text, "info marker"), "explicit info line");
    check(contains(text, "warning marker"), "explicit warning line");
    check(contains(text, "critical marker"), "explicit critical line");
    check(contains(text, "ECS entity=42"), "ECS entity id");
    check(contains(text, "component=Gold"), "ECS component");
    check(contains(text, "system=TestEcs"), "ECS system");
    check(contains(text, "depositGold: member=0 amount=30"), "ECS operation log");
    check(contains(text, "onHand 100 -> 70"), "ECS before/after values");
    check(contains(text, "qt routed marker"), "Qt qDebug routed to log");
    check(contains(text, "qt warning marker"), "Qt qWarning routed to log");

    // Level filtering: Info should hide debug output but keep info and above.
    Logger::instance().init(dir.path(), "filtered.log", Logger::Level::Info);
    Logger::instance().debug("hidden debug");
    Logger::instance().info("visible info");
    qDebug() << "hidden qt debug";
    qInfo() << "visible qt info";
    const QString filtered = readFile(dir.filePath("filtered.log"));
    check(!contains(filtered, "hidden debug"), "debug filtered by level");
    check(!contains(filtered, "hidden qt debug"), "Qt debug filtered by level");
    check(contains(filtered, "visible info"), "info present at Info level");
    check(contains(filtered, "visible qt info"), "Qt info present at Info level");

    // Rotation: force several writes past a small max size.
    Logger::instance().init(dir.path(), "rotate.log", Logger::Level::Debug, 500);
    for (int i = 0; i < 200; ++i)
        Logger::instance().info(QString("rotation line %1").arg(i));
    check(QFile::exists(dir.filePath("rotate.log.1")), "log rotation backup");

    Logger::instance().shutdown();
    if (Logger::instance().isOpen()) {
        std::fprintf(stderr, "FAIL: logger still open after shutdown\n");
        ok = false;
    }

    if (!ok)
        return 1;
    std::printf("PASS: logger file sink, Qt routing, ECS context, level filter, shutdown\n");
    return 0;
}
