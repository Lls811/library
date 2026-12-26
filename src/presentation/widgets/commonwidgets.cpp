#include "presentation/widgets/commonwidgets.h"

#include "presentation/style/styletokens.h"

#include <QHBoxLayout>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScrollArea>
#include <QTimer>
#include <QVBoxLayout>

namespace Library::Presentation {

// ------------------------------------------------------------------ PagerWidget
PagerWidget::PagerWidget(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("uiTableFoot"));
    setAttribute(Qt::WA_StyledBackground, true);
    setFixedHeight(46);
    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(14, 0, 14, 0);
    root->setSpacing(4);
    summary = new QLabel(QStringLiteral("显示 0-0 / 共 0 条"), this);
    root->addWidget(summary);
    root->addStretch();
    pagesLayout = new QHBoxLayout;
    pagesLayout->setSpacing(4);
    root->addLayout(pagesLayout);
}

void PagerWidget::setSummary(const QString &text) { summary->setText(text); }

void PagerWidget::setPage(int current, int pageCount)
{
    QLayoutItem *item;
    while ((item = pagesLayout->takeAt(0)) != nullptr) {
        delete item->widget();
        delete item;
    }
    const auto addButton = [this](const QString &text, int page, bool active) {
        auto *button = new QPushButton(text, this);
        button->setObjectName(QStringLiteral("uiPager"));
        button->setProperty("active", active ? QStringLiteral("true")
                                             : QStringLiteral("false"));
        button->setFixedSize(26, 26);
        button->setEnabled(page > 0);
        if (page > 0) {
            connect(button, &QPushButton::clicked, this,
                    [this, page] { emit pageRequested(page); });
        }
        pagesLayout->addWidget(button);
    };
    addButton(QStringLiteral("‹"), current > 1 ? current - 1 : 0, false);
    const int first = qMax(1, current - 1);
    const int last = qMin(pageCount, first + 2);
    for (int i = first; i <= last; ++i) {
        addButton(QString::number(i), i, i == current);
    }
    addButton(QStringLiteral("›"), current < pageCount ? current + 1 : 0, false);
}

// ------------------------------------------------------------------ DetailDrawer
DetailDrawer::DetailDrawer(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("detailDrawer"));
    setAttribute(Qt::WA_StyledBackground, true);
    // 抽屉背景是不透明白色：明确声明后滑入动画移动时不会留下旧文字像素。
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    setFixedWidth(Tokens::DrawerWidth);
    hide();

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto *header = new QFrame(this);
    header->setObjectName(QStringLiteral("drawerHeader"));
    header->setAttribute(Qt::WA_StyledBackground, true);
    header->setFixedHeight(60);
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(20, 0, 20, 0);
    title = new QLabel(QStringLiteral("详情"), header);
    title->setObjectName(QStringLiteral("drawerTitle"));
    headerLayout->addWidget(title);
    headerLayout->addStretch();
    auto *close = new QPushButton(QStringLiteral("✕"), header);
    close->setObjectName(QStringLiteral("uiTextButton"));
    close->setFixedSize(30, 30);
    headerLayout->addWidget(close);
    connect(close, &QPushButton::clicked, this, &DetailDrawer::closeDrawer);
    root->addWidget(header);

    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *bodyWidget = new QWidget;
    body = new QVBoxLayout(bodyWidget);
    body->setContentsMargins(18, 18, 20, 20);
    body->setSpacing(0);
    scroll->setWidget(bodyWidget);
    root->addWidget(scroll, 1);

    auto *footerFrame = new QFrame(this);
    footerFrame->setObjectName(QStringLiteral("drawerFooter"));
    footerFrame->setAttribute(Qt::WA_StyledBackground, true);
    footer = new QHBoxLayout(footerFrame);
    footer->setContentsMargins(20, 14, 20, 14);
    footer->setSpacing(8);
    footer->addStretch();
    root->addWidget(footerFrame);
}

void DetailDrawer::setTitle(const QString &text) { title->setText(text); }
QVBoxLayout *DetailDrawer::bodyLayout() const { return body; }
QHBoxLayout *DetailDrawer::footerLayout() const { return footer; }

void DetailDrawer::openDrawer()
{
    opened = true;
    // 连续打开不同图书时先终止上一次滑入，避免两个动画叠加造成位置/画面残影。
    if (slide) {
        slide->stop(); // DeleteWhenStopped 会立即销毁动画并自动清空 QPointer
        slide.clear();
    }
    const QPoint target(parentWidget() ? parentWidget()->width() - width() : x(), y());
    move(target);
    show();
    raise();
    auto *animation = new QPropertyAnimation(this, "pos", this);
    slide = animation;
    animation->setDuration(180);
    animation->setStartValue(QPoint(parentWidget() ? parentWidget()->width() : target.x() + width(),
                                    target.y()));
    animation->setEndValue(target);
    // 动画结束再刷新一次抽屉与遮罩，清掉半透明遮罩上可能残存的旧帧。
    connect(animation, &QPropertyAnimation::finished, this, [this] {
        update();
        if (parentWidget()) parentWidget()->update();
    });
    animation->start(QPropertyAnimation::DeleteWhenStopped);
}

void DetailDrawer::closeDrawer()
{
    opened = false;
    if (slide) {
        slide->stop();
        slide.clear();
    }
    hide();
    emit closed();
}

// ------------------------------------------------------------------ Toast
Toast::Toast(QWidget *parent)
    : QLabel(parent)
{
    setObjectName(QStringLiteral("uiToast"));
    setAttribute(Qt::WA_StyledBackground, true);
    setAlignment(Qt::AlignCenter);
    hide();
    setFixedHeight(38);
    hideTimer = new QTimer(this);
    hideTimer->setSingleShot(true);
    connect(hideTimer, &QTimer::timeout, this, &QLabel::hide);
}

void Toast::showMessage(const QString &text, int milliseconds)
{
    setText(text);
    adjustSize();
    if (parentWidget()) {
        move((parentWidget()->width() - width()) / 2,
             parentWidget()->height() - height() - 36);
    }
    show();
    raise();
    // 重启同一个计时器，避免连续两条提示时上一条的计时器提前隐藏新消息。
    hideTimer->start(qMax(100, milliseconds));
}

} // namespace Library::Presentation
