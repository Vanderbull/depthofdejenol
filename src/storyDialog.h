#ifndef storyDialog_H
#define storyDialog_H

#include <QDialog>
#include <QLabel>
#include <QPropertyAnimation>
#include <QPauseAnimation>
#include <QSequentialAnimationGroup>
#include <QVBoxLayout>
#include <QGraphicsOpacityEffect>
#include <QKeyEvent>
#include <QPainter>
#include <QPixmap>
#include <QDebug>

class storyDialog : public QDialog {
    Q_OBJECT
public:
    explicit storyDialog(QWidget *parent = nullptr) : QDialog(parent) 
    {
        setWindowFlags(Qt::FramelessWindowHint);    
        QVBoxLayout *layout = new QVBoxLayout(this);
        m_label = new QLabel("", this);
        m_label->setAlignment(Qt::AlignCenter);
        m_label->setWordWrap(true);
        QPalette pal = m_label->palette();
        pal.setColor(QPalette::WindowText, Qt::white);
        m_label->setPalette(pal);
        m_label->setFont(QFont("Georgia", 24));
        QGraphicsOpacityEffect *eff = new QGraphicsOpacityEffect(this);
        m_label->setGraphicsEffect(eff);
        layout->addWidget(m_label);
        m_group = new QSequentialAnimationGroup(this);
        // --- LOAD TILES FROM ONE IMAGE ---
        loadStoryTiles("resources/images/story_spritesheet.png"); // Use your actual filename
        showFullScreen();
        showNextPart();
    }

protected:
    void paintEvent(QPaintEvent *event) override 
    {
        Q_UNUSED(event);
        QPainter painter(this);
        if (!m_currentBg.isNull()) {
            painter.drawPixmap(rect(), m_currentBg.scaled(size(), 
                               Qt::KeepAspectRatioByExpanding, 
                               Qt::SmoothTransformation));
        } else {
            painter.fillRect(rect(), Qt::black);
        }
    }

    void keyPressEvent(QKeyEvent *event) override 
    {
        if (event->key() == Qt::Key_Space || event->key() == Qt::Key_Enter || event->key() == Qt::Key_Return) {
            m_group->stop();      
            showNextPart();       
        } else if (event->key() == Qt::Key_Escape) {
            accept();             
        } else {
            QDialog::keyPressEvent(event);
        }
    }

private:
    QLabel *m_label;
    QSequentialAnimationGroup *m_group;
    QPixmap m_currentBg;
    QList<QPixmap> m_storyTiles; // Stores the extracted tiles
    int m_currentPart = 0;
    // Canonical intro background text: docs/BACKGROUND_STORY.md.
    QStringList m_storyParts = {
        "Long before the city of Marlith rose above the ash, Rohin was the jewel of the realm—a sprawling citadel of brass, carved basalt, and ever-burning lantern spires. Built over a vast subterranean rift, the city's wealth came from the seemingly endless seams of rare ore and luminous crystal buried beneath its foundations. For centuries, Rohin's guilds of smiths, miners, and scholars worked in harmony, pushing their shafts deeper into the earth with every generation. At the height of this prosperity, Rohin was a beacon of trade and learning, unaware that the very riches that built its towers were the seal keeping something far older asleep.",
        "That prosperity began to fracture when the deepest excavation teams broke through into the Black Lands—a lightless, subterranean expanse older than the city itself. The tunnels there were not carved by Rohin's picks, and the stone drank in torchlight rather than reflecting it. Miners began returning with strange relics, feverish whispers, and fractured memories of corridors that shifted when no one was looking. The city's elders tried to contain the rumors, sealing the lower lifts and dispatching scholars to translate the alien markings found along the cavern walls, but the allure of what lay in the dark proved too strong to ignore.",
        "Within a single winter, the excavations awakened whatever slept in the Black Lands. The air rising from the shafts turned bitter and sulfurous, lanterns guttered out on their own, and the first monstrous shapes crawled up from the lower levels. Rohin's proud guard marched downward in ordered ranks, expecting beasts or bandits, only to be swallowed by an endless tide of creatures born of shadow and ancient malice. One by one, the deep outposts went silent, and the great lifts—built to haul ore and treasure—became conduits for the horror below.",
        "When the surface gates finally fell, panic tore through the streets of Rohin. Fires consumed the scholar districts and the great archives, reducing centuries of maps, histories, and warnings to drifting ash. Only a handful of survivors managed to fight their way out of the crumbling citadel, clinging to whatever fragments of manuscripts and weapons they could carry. Behind them, the city they had known collapsed inward, burying its plazas, towers, and shattered vaults beneath layers of rubble and darkness.",
        "Those who lived through the fall swore an oath never to let the Black Lands breach the surface again. Standing watch over the ruins of what historians would one day call Dejenol, they became the first guardians of a sealed grave—building rough stone walls to keep the depths locked away and passing down fragmented warnings to future generations.",
        "In Black Lands, you step into those final, desperate days of Rohin: descending into the newly breached abyss not for glory or loot, but to uncover what woke in the dark, salvage what remains of the city's knowledge, and survive long enough to seal the gate."
    };
    // Helper to slice the large image into 6 pieces (2x3 grid)
    void loadStoryTiles(const QString &fileName) 
    {
        QPixmap fullImage;
        if (!fullImage.load(fileName)) {
            qDebug() << "Failed to load composite image:" << fileName;
            return;
        }
        int tileWidth = fullImage.width() / 2;
        int tileHeight = fullImage.height() / 3;
        for (int row = 0; row < 3; ++row) {
            for (int col = 0; col < 2; ++col) {
                // Extract the specific rectangle for this part
                m_storyTiles.append(fullImage.copy(col * tileWidth, row * tileHeight, tileWidth, tileHeight));
            }
        }
    }
    
    void showNextPart() 
    {
        if (m_currentPart >= m_storyParts.size()) {
            accept(); 
            return;
        }

        // Set the current background from the sliced tiles
        if (m_currentPart < m_storyTiles.size()) {
            m_currentBg = m_storyTiles[m_currentPart];
            update(); 
        }

        m_label->setText(m_storyParts[m_currentPart]);
        m_currentPart++;
        m_label->graphicsEffect()->setProperty("opacity", 0.0);
        m_group->clear();
        QPropertyAnimation *fadeIn = new QPropertyAnimation(m_label->graphicsEffect(), "opacity");
        fadeIn->setDuration(1000);
        fadeIn->setStartValue(0.0);
        fadeIn->setEndValue(1.0);
        QPauseAnimation *pause = new QPauseAnimation(4000, this);
        QPropertyAnimation *fadeOut = new QPropertyAnimation(m_label->graphicsEffect(), "opacity");
        fadeOut->setDuration(1000);
        fadeOut->setStartValue(1.0);
        fadeOut->setEndValue(0.0);
        m_group->addAnimation(fadeIn);
        m_group->addAnimation(pause);
        m_group->addAnimation(fadeOut);
        disconnect(m_group, &QSequentialAnimationGroup::finished, nullptr, nullptr);
        connect(m_group, &QSequentialAnimationGroup::finished, this, &storyDialog::showNextPart);
        m_group->start();
    }
};

#endif
