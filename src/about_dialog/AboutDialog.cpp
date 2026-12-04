#include "AboutDialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>

AboutDialog::AboutDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle("Depth of Dejenol: Blacklands");
    setFixedSize(650, 500);
    setWindowFlags(windowFlags().setFlag(Qt::WindowContextHelpButtonHint, false));
    setupUi();
}

void AboutDialog::setupUi()
{
    auto *mainLayout = new QVBoxLayout(this);

    auto *scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);

    auto *scrollContent = new QWidget();
    auto *scrollLayout = new QVBoxLayout(scrollContent);

    const QString aboutText = QStringLiteral(
        "<h2>DEPTH OF DEJENOL: BLACKLANDS</h2>"
        "<p><b>Credits:</b> Coded by Rixxter</p>");

    auto *infoText = new QLabel(aboutText);
    infoText->setWordWrap(true);
    infoText->setTextFormat(Qt::RichText);
    infoText->setAlignment(Qt::AlignTop);

    scrollLayout->addWidget(infoText);
    scrollLayout->addStretch();
    scrollArea->setWidget(scrollContent);

    auto *closeButton = new QPushButton(tr("OK"));
    closeButton->setDefault(true);
    auto *buttonLayout = new QHBoxLayout();
    buttonLayout->addStretch();
    buttonLayout->addWidget(closeButton);
    buttonLayout->addStretch();

    mainLayout->addWidget(scrollArea);
    mainLayout->addLayout(buttonLayout);

    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
}

AboutDialog::~AboutDialog() = default;
