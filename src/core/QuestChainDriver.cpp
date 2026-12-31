#include "QuestChainDriver.h"
#include "ecs/QuestEcs.h"
#include "QuestChain.h"
#include "gameStateManager.h"
#include "src/journal_dialog/JournalDialog.h"
#include "DungeonLevelState.h"

int QuestChainDriver::deepestFloor() {
    gameStateManager* gsm = gameStateManager::instance();
    int d = gsm->getGameValue("DeepestFloor").toInt();
    if (d < 1) d = gsm->getGameValue("DungeonLevel").toInt();
    return d;
}

QList<int> QuestChainDriver::defeatedBossFloors() {
    QList<int> floors;
    for (int i = 1; i <= 15; ++i) {
        if (DungeonLevelRegistry::instance().hasLevel(i)) {
            if (DungeonLevelRegistry::instance().levelForEdit(i).bossDefeated) {
                floors.append(i);
            }
        }
    }
    return floors;
}

QStringList QuestChainDriver::itemsHeld() {
    QStringList items;
    auto& members = gameStateManager::instance()->getPartyMembers();
    for (const auto& member : members) {
        for (const auto& item : member.inventory) {
            if (!items.contains(item.name)) {
                items.append(item.name);
            }
        }
    }
    return items;
}

bool QuestChainDriver::isChainComplete() {
    return QuestEcs::instance().isMainComplete(0);
}

int QuestChainDriver::nextStepIndex() {
    return QuestEcs::instance().mainStep(0);
}

QString QuestChainDriver::progressText() {
    return QuestEcs::instance().mainProgressText(0);
}

QuestChainDriver::AdvanceResult QuestChainDriver::advance() {
    AdvanceResult result;

    gameStateManager* gsm = gameStateManager::instance();
    const int floor = deepestFloor();
    const QList<int> bossList = defeatedBossFloors();
    const QSet<int> bosses(bossList.begin(), bossList.end());
    const QStringList items = itemsHeld();

    QuestEcs::instance().ensureParty(gsm->getPartyMembers().size());
    const QuestEcs::MainResult r = QuestEcs::instance().syncDungeon(floor, bosses, items);

    for (const MainReward& reward : r.rewards) {
        const QuestStep& step = QuestChain::step(reward.stepIndex);

        // Skill-based bonus rewards (slice 6.1i)
        QStringList members = gsm->getGameValue("PartyMemberNames").toStringList();
        int skillLevel = 0;
        for (const QString& member : members) {
            QVariantMap skillMap = gsm->getGameValue(QStringLiteral("%1.SkillLevels").arg(member)).toMap();
            if (skillMap.contains(step.skillId)) {
                int level = skillMap[step.skillId].toInt();
                if (level > skillLevel) skillLevel = level;
            }
        }

        int bonusGold = 0;
        int bonusXp = 0;
        if (skillLevel >= step.minSkillLevel && step.skillBonusGold > 0) {
            bonusGold = step.skillBonusGold * ((skillLevel - step.minSkillLevel) / step.skillBonusDivisor + 1);
            gsm->addGold(bonusGold);
            JournalDialog::addEntry(QStringLiteral("Quest"),
                QStringLiteral("Skill bonus: +%1 gold for %2 (skill level %3)")
                    .arg(bonusGold).arg(step.skillId).arg(skillLevel));
        }
        if (skillLevel >= step.minSkillLevel && step.skillBonusXp > 0) {
            bonusXp = step.skillBonusXp * ((skillLevel - step.minSkillLevel) / step.skillBonusDivisor + 1);
            gsm->addExperienceToParty(bonusXp);
            JournalDialog::addEntry(QStringLiteral("Quest"),
                QStringLiteral("Skill bonus: +%1 XP for %2 (skill level %3)")
                    .arg(bonusXp).arg(step.skillId).arg(skillLevel));
        }

        const int totalGold = reward.gold + bonusGold;
        const int totalXp = reward.xp + bonusXp;
        if (totalGold > 0) gsm->addGold(totalGold);
        if (totalXp > 0) gsm->addExperienceToParty(totalXp);

        JournalDialog::addEntry(QStringLiteral("Quest"),
            QStringLiteral("Quest reward for '%1': +%2 gold, +%3 XP")
                .arg(step.title).arg(totalGold).arg(totalXp));

        StepReward sr;
        sr.stepIndex = reward.stepIndex;
        sr.stepId = reward.stepId;
        sr.stepTitle = reward.stepTitle;
        sr.gold = totalGold;
        sr.xp = totalXp;
        result.grantedRewards.append(sr);
    }

    result.chainJustCompleted = r.chainComplete;
    return result;
}
