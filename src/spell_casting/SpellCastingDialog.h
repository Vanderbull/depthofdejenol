#ifndef SPELLCASTINGDIALOG_H
#define SPELLCASTINGDIALOG_H

#include <QDialog>
#include <QListWidget>
#include <QLabel>
#include <QPushButton>
#include <QComboBox>
#include <QTextEdit>
#include <QGroupBox>
#include <QJsonObject>
#include <QJsonArray>
#include <QObject>

// Forward declaration
class gameStateManager;

// Spell effect result structure
struct SpellResult {
    bool success = false;
    QString message;
    int damageDealt = 0;
    int healingDone = 0;
    QString effectApplied;
};

class SpellCastingDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SpellCastingDialog(QWidget *parent = nullptr, bool inCombat = false);
    virtual ~SpellCastingDialog();

    // Get the result of the last cast spell (for DungeonDialog to use)
    SpellResult getLastSpellResult() const { return m_lastResult; }
    bool wasSpellCast() const { return m_spellWasCast; }

    // Cast a specific spell by name without UI (no message box/close).
    // Returns false if unknown, not a combat spell while in combat, or unaffordable.
    bool castPreparedSpell(const QString& spellName, SpellResult& out);
    void setCastInCombat(bool inCombat) { m_inCombat = inCombat; }

signals:
    void spellCast(const QString& spellName, const SpellResult& result);
    void damageDealt(int damage);
    void healingDone(int healing);
    void buffApplied(const QString& buffName, int duration);

private slots:
    void onCategoryChanged(int index);
    void onSpellSelected(QListWidgetItem* item);
    void onCastClicked();
    void onCancelClicked();

private:
    void loadSpellsFromJson();
    void populateCategories();
    void populateSpellList(const QString& category);
    void updateSpellDetails(const QJsonObject& spell);
    void updateManaDisplay();

    // Find a spell's JSON + category by name (exact, then case-insensitive).
    bool findSpellJson(const QString& name, QJsonObject& spell, QString& category) const;
    // Route a spell JSON to the right effect handler (no mana spend).
    void computeSpellResult(const QJsonObject& spell, const QString& category, SpellResult& out);

    // Spell effect implementations
    SpellResult castDamageSpell(const QJsonObject& spell);
public:
    SpellResult castHealingSpell(const QJsonObject& spell);

private:
    SpellResult castBuffSpell(const QJsonObject& spell);
    SpellResult castUtilitySpell(const QJsonObject& spell);
    
    int calculateSpellDamage(const QString& damageRange, int intelligence);
    int calculateHealing(const QString& healAmount, int wisdom);

    // UI Elements
    QComboBox* m_categoryCombo;
    QListWidget* m_spellList;
    QTextEdit* m_spellDescription;
    QLabel* m_manaLabel;
    QLabel* m_spellNameLabel;
    QLabel* m_manaCostLabel;
    QLabel* m_levelRequiredLabel;
    QPushButton* m_castButton;
    QPushButton* m_cancelButton;
    QGroupBox* m_detailsGroup;

    // Data
    QJsonObject m_spellsData;
    QJsonObject m_selectedSpell;
    SpellResult m_lastResult;
    bool m_spellWasCast = false;
    bool m_inCombat = false;
    
    // Spell categories from spells.json
    QStringList m_categories;
};

#endif // SPELLCASTINGDIALOG_H
