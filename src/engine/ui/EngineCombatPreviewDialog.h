#ifndef ENGINE_UI_ENGINE_COMBAT_PREVIEW_DIALOG_H
#define ENGINE_UI_ENGINE_COMBAT_PREVIEW_DIALOG_H

#include <QDialog>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QList>
#include <QString>
#include <QTextEdit>
#include <QVariantMap>

class QLabel;

// Debug/playtest view of the engine facade: fixed encounter -> CombatEngine ->
// QGraphicsScene arena + log. Existing game combat remains authoritative.
class EngineCombatPreviewDialog : public QDialog {
    Q_OBJECT
public:
    explicit EngineCombatPreviewDialog(QWidget *parent = nullptr);
    ~EngineCombatPreviewDialog() override;

private slots:
    void rerun();

private:
    void loadAndShow();

    QGraphicsView *m_view = nullptr;
    QTextEdit *m_log = nullptr;
    QLabel *m_title = nullptr;
    QGraphicsScene *m_scene = nullptr;
};

#endif // ENGINE_UI_ENGINE_COMBAT_PREVIEW_DIALOG_H