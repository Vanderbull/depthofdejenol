#include "GuildCatalog.h"

#include <QFile>
#include <QTextStream>
#include <QStringList>
#include <QDebug>

namespace {

QStringList splitCsv(const QString& line) {
    // MDATA1_guilds.csv is simple: no embedded commas/quotes in this dataset.
    return line.split(',', Qt::SkipEmptyParts);
}

int toInt(const QString& s, int def = 0) {
    bool ok = false;
    int v = s.trimmed().toInt(&ok);
    return ok ? v : def;
}

double toDouble(const QString& s, double def = 0.0) {
    bool ok = false;
    double v = s.trimmed().toDouble(&ok);
    return ok ? v : def;
}

} // namespace

GuildCatalog& GuildCatalog::instance() {
    static GuildCatalog catalog;
    return catalog;
}

bool GuildCatalog::loadFromCsv(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "GuildCatalog: cannot open" << path;
        return false;
    }
    QTextStream in(&file);
    QString header = in.readLine();
    if (header.isEmpty()) return false;
    const QStringList cols = splitCsv(header);
    auto col = [&](const char* name) -> int {
        return cols.indexOf(QString::fromLatin1(name));
    };

    const int cName = col("name");
    const int cHits = col("averageHits");
    const int cMax = col("MaxLevel");
    const int cMH = col("MH");
    const int cExp = col("expFactor");
    const int cLevelMod = col("levelMod");
    const int cQuest = col("questPercentage");
    const int cReqStr = col("req_Str");
    const int cReqInt = col("req_Int");
    const int cReqWis = col("req_Wis");
    const int cReqCon = col("req_Con");
    const int cReqCha = col("req_Cha");
    const int cReqDex = col("req_Dex");
    const int cReqU7 = col("req_U7");
    const int cAlign = col("alignment");
    const int cRace = col("RaceMask");
    const int cUnknowns[] = {col("u3"), col("u7"), col("u8"), col("u12"), col("u13"),
                            col("u14"), col("u15"), col("u16"), col("u17"), col("u18")};
    const int cAbility[7] = {col("abilityrate_0"), col("abilityrate_1"), col("abilityrate_2"),
                            col("abilityrate_3"), col("abilityrate_4"), col("abilityrate_5"),
                            col("abilityrate_6")};
    int cSpell[38];
    for (int i = 0; i < 38; ++i) cSpell[i] = col(QString("spellstuff_%1").arg(i).toLatin1().constData());

    m_guilds.clear();
    QString line;
    int id = 0;
    while (!in.atEnd()) {
        line = in.readLine();
        if (line.trimmed().isEmpty()) continue;
        const QStringList f = splitCsv(line);
        if (f.size() < cols.size()) continue;
        GuildDef g;
        g.id = id++;
        g.name = f.value(cName).trimmed();
        g.prog.averageHits = toInt(f.value(cHits));
        g.prog.maxLevel = toInt(f.value(cMax));
        g.prog.MH = toInt(f.value(cMH));
        g.prog.expFactor = toDouble(f.value(cExp));
        g.prog.levelMod = toDouble(f.value(cLevelMod));
        g.prog.questPercentage = toInt(f.value(cQuest));
        g.reqs.reqStr = toInt(f.value(cReqStr));
        g.reqs.reqInt = toInt(f.value(cReqInt));
        g.reqs.reqWis = toInt(f.value(cReqWis));
        g.reqs.reqCon = toInt(f.value(cReqCon));
        g.reqs.reqCha = toInt(f.value(cReqCha));
        g.reqs.reqDex = toInt(f.value(cReqDex));
        g.reqs.reqU7 = toInt(f.value(cReqU7));
        g.reqs.alignment = toInt(f.value(cAlign));
        g.reqs.raceMask = static_cast<quint16>(toInt(f.value(cRace)));
        const int u[] = {cUnknowns[0], cUnknowns[1], cUnknowns[2], cUnknowns[3], cUnknowns[4],
                        cUnknowns[5], cUnknowns[6], cUnknowns[7], cUnknowns[8], cUnknowns[9]};
        int* dst[] = {&g.u3, &g.u7, &g.u8, &g.u12, &g.u13, &g.u14, &g.u15, &g.u16, &g.u17, &g.u18};
        for (int i = 0; i < 10; ++i) *dst[i] = toInt(f.value(u[i]));
        for (int i = 0; i < 7; ++i) g.abilityRates[i] = static_cast<float>(toDouble(f.value(cAbility[i])));
        for (int i = 0; i < 38; ++i) g.spellStuff[i] = static_cast<float>(toDouble(f.value(cSpell[i])));
        m_guilds.append(g);
    }
    return !m_guilds.isEmpty();
}

const GuildDef* GuildCatalog::byName(const QString& name) const {
    for (const GuildDef& g : m_guilds)
        if (g.name.compare(name, Qt::CaseInsensitive) == 0) return &g;
    return nullptr;
}