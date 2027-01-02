#ifndef SEERDIALOG_H
#define SEERDIALOG_H

#include <QDialog>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>

#include "gameStateManager.h"
#include "core/CityHeader.h"
#include <QObject>

class SeerDialog : public QDialog
{
    Q_OBJECT
public:
    explicit SeerDialog(QWidget *parent = nullptr);
    ~SeerDialog();
private slots:
    void on_characterButton_clicked();
    void on_monsterButton_clicked();
    void on_itemButton_clicked();
    void on_exitButton_clicked();
private:
    QLineEdit *searchLineEdit;
    QLabel *welcomeLabel;
    CityHeader *m_cityHeader = nullptr;
    QPushButton *characterButton;
    QPushButton *monsterButton;
    QPushButton *itemButton;
    QPushButton *exitButton;
    QVBoxLayout *mainLayout;
    QHBoxLayout *buttonLayout;
    bool paySeer(int cost);
    void refreshGoldLabel();
    QString divineCharacter(const QString& term) const;
    QString divineMonster(const QString& term) const;
    QString divineItem(const QString& term) const;
};

#endif // SEERDIALOG_H
