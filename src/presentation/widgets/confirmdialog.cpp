#include "presentation/widgets/confirmdialog.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace Library::Presentation {

bool ConfirmDialog::ask(QWidget *parent, const QString &title, const QString &text,
                        const QString &confirmText, bool danger)
{
    QDialog dialog(parent);
    dialog.setObjectName(QStringLiteral("uiConfirmDialog"));
    dialog.setAttribute(Qt::WA_StyledBackground, true);
    dialog.setWindowTitle(title);
    dialog.setFixedWidth(400);
    dialog.setProperty("normal", danger ? QStringLiteral("false") : QStringLiteral("true"));
    dialog.setModal(true);

    auto *root = new QVBoxLayout(&dialog);
    root->setContentsMargins(22, 22, 24, 18);
    root->setSpacing(0);

    auto *head = new QHBoxLayout;
    head->setSpacing(12);
    auto *icon = new QLabel(danger ? QStringLiteral("!") : QStringLiteral("?"), &dialog);
    icon->setObjectName(QStringLiteral("uiDialogIcon"));
    icon->setFixedSize(32, 32);
    icon->setAlignment(Qt::AlignCenter);
    head->addWidget(icon, 0, Qt::AlignTop);

    auto *headText = new QVBoxLayout;
    headText->setSpacing(8);
    auto *titleLabel = new QLabel(title, &dialog);
    titleLabel->setObjectName(QStringLiteral("uiDialogTitle"));
    auto *textLabel = new QLabel(text, &dialog);
    textLabel->setObjectName(QStringLiteral("uiDialogText"));
    textLabel->setWordWrap(true);
    headText->addWidget(titleLabel);
    headText->addWidget(textLabel);
    head->addLayout(headText, 1);
    root->addLayout(head);

    auto *buttons = new QHBoxLayout;
    buttons->addStretch();
    auto *cancel = new QPushButton(QStringLiteral("取消"), &dialog);
    auto *confirm = new QPushButton(confirmText, &dialog);
    confirm->setProperty("kind", danger ? QStringLiteral("danger")
                                        : QStringLiteral("primary"));
    buttons->addWidget(cancel);
    buttons->addWidget(confirm);
    root->addSpacing(22);
    root->addLayout(buttons);

    connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    connect(confirm, &QPushButton::clicked, &dialog, &QDialog::accept);

    return dialog.exec() == QDialog::Accepted;
}

} // namespace Library::Presentation
