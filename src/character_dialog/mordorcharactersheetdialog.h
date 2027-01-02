#pragma once
#include <QDialog>
#include <QWidget>
#include "charactersheet_model.h"
#include "core/CityHeader.h"

class QComboBox;
class QTabWidget;

// Mordor: The Depths of Dejenol (1995)-inspired character sheet.
// Prints the character-sheet data model (charactersheet_model.h) as plain
// monospace text across tabs — no tables, no scrollbars. Switch party member
// to refresh.
class MordorCharacterSheetDialog : public QDialog {
    Q_OBJECT
public:
    explicit MordorCharacterSheetDialog(QWidget *parent = nullptr);
private:
    void refresh();
    void buildTabs();
    void fillIdentityAttributes(const CharacterSheetData& d, QWidget* page);
    void fillVitalsStatus(const CharacterSheetData& d, QWidget* page);
    void fillEquipment(const CharacterSheetData& d, QWidget* page);
    void fillBackpack(const CharacterSheetData& d, QWidget* page);
    void fillSpells(const CharacterSheetData& d, QWidget* page);
    void fillGuildsCompanions(const CharacterSheetData& d, QWidget* page);

    QComboBox *m_memberCombo = nullptr;
    QTabWidget *m_tabs = nullptr;
    CityHeader *m_cityHeader = nullptr;
    CharacterSheetData m_model;
    bool m_hasModel = false;
};