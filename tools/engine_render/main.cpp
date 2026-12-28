#include "engine/combat/EnginePreview.h"
#include "engine/render/QGraphicsArenaRenderer.h"

#include <QApplication>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QPainter>
#include <QPixmap>
#include <QString>
#include <QStringList>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QWidget>
#include <QDebug>
#include <QList>
#include <QVariantMap>
#include <memory>

namespace {

} // namespace

int main(int argc, char** argv)
{
    QApplication app(argc, argv);

    QString savePath;
    const QStringList args = app.arguments();
    for (int i = 1; i < args.size(); ++i) {
        if (args.at(i) == QLatin1String("--save") && i + 1 < args.size())
            savePath = args.at(++i);
    }

    QList<QVariantMap> bestiary;
    QString error;
    if (!enginepreview::loadBestiary(&bestiary, &error)) {
        qCritical().noquote() << "render_preview: cannot load bestiary:" << error;
        return 1;
    }

    const auto encounter = enginepreview::buildEncounter(bestiary);
    const CombatResult result = enginepreview::runEncounter(encounter, 0x3003u);

    QGraphicsArenaRenderer renderer;
    auto scene = std::unique_ptr<QGraphicsScene>(renderer.buildScene(
        result, bestiary,
        QStringLiteral("Engine render preview — 2x Goblin + 1x Orc")));

    if (!savePath.isEmpty()) {
        const QRectF bounds = scene->sceneRect();
        QPixmap pixmap(bounds.size().toSize());
        pixmap.fill(Qt::black);
        QPainter painter(&pixmap);
        scene->render(&painter);
        painter.end();
        if (pixmap.isNull()) {
            qCritical().noquote() << "render_preview: empty render";
            return 1;
        }
        if (!pixmap.save(savePath, "PNG")) {
            qCritical().noquote() << "render_preview: cannot write" << savePath;
            return 1;
        }
        qInfo().noquote() << "render_preview: wrote" << savePath << pixmap.size();
        return 0;
    }

    QWidget window;
    auto* layout = new QVBoxLayout(&window);
    auto* view = new QGraphicsView(scene.get(), &window);
    view->setRenderHint(QPainter::Antialiasing);
    view->setDragMode(QGraphicsView::NoDrag);
    layout->addWidget(view, 1);

    auto* log = new QTextEdit(&window);
    log->setReadOnly(true);
    log->setPlainText(result.log.join(QStringLiteral("\n")));
    log->setMaximumHeight(200);
    layout->addWidget(log);

    window.setWindowTitle(QStringLiteral("Depth of Dejenol — Engine Render Preview"));
    window.resize(1240, 900);
    window.show();
    return app.exec();
}