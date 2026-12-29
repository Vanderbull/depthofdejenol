#ifndef CREATECHARACTERDIALOG_H
#define CREATECHARACTERDIALOG_H

#include <QDialog>
#include <QLineEdit>
#include <QPushButton>
#include <QComboBox>
#include <QSpinBox>
#include <QLabel>
#include <QListWidget>
#include <QMap>
#include <QVector>
#include <QString>
#include "src/race_data/RaceData.h" 
#include "gameStateManager.h"
#include <QObject>

class CreateCharacterDialog : public QDialog
{
    Q_OBJECT

public:
    explicit CreateCharacterDialog(const QVector<RaceStats>& raceData, const QVector<QString>& guildData, QWidget *parent = nullptr);
    ~CreateCharacterDialog();
signals:
    /**
     * @brief Signal emitted upon successful creation and saving of a new character.
     * @param characterName The name of the character that was created.
     */
    void characterCreated(const QString &characterName);
private slots:
    void updateRaceStats(int index); 
    void onSaveCharacterClicked(); 
    void onExitClicked(); 
private:
    QLabel *m_guildPopup = nullptr;
protected:
    void leaveEvent(QEvent *event) override;
    // Helper Functions
    void updateAlignmentOptions(const RaceStats& race);
    void updateGuildListStyle(const RaceStats& race);
    bool guildStatsMet(const QString& guildName) const;
    void updateSpinBoxLimits();
    // UI components
    QLineEdit *nameEdit = nullptr;
    QComboBox *raceBox = nullptr;
    QComboBox *sexBox = nullptr;
    QComboBox *alignmentBox = nullptr;
    QListWidget *guildsListWidget = nullptr;
    // Stat Distribution Components
    QMap<QString, QSpinBox*> statSpinBoxes; 
    QMap<QString, QLabel*> statRangeLabels; 
    QMap<QString, QLabel*> statValueLabels; 
    QLabel *statPointsLeftLabel = nullptr; 
    // Data members
    QVector<RaceStats> raceData;
    QVector<QString> guildData;
    int statPoints = 5;
};

#endif // CREATECHARACTERDIALOG_H 
