#ifndef LIBRARY_PRESENTATION_WIDGETS_COMMONWIDGETS_H
#define LIBRARY_PRESENTATION_WIDGETS_COMMONWIDGETS_H

#include <QFrame>
#include <QLabel>
#include <QPointer>

class QHBoxLayout;
class QPropertyAnimation;
class QVBoxLayout;
class QScrollArea;
class QTimer;

namespace Library::Presentation {

// 表格页脚分页条：显示「显示 x-y / 共 n 条」+ 页码按钮。
class PagerWidget final : public QFrame
{
    Q_OBJECT
public:
    explicit PagerWidget(QWidget *parent = nullptr);
    void setSummary(const QString &text);
    void setPage(int current, int pageCount);

signals:
    void pageRequested(int page);

private:
    QLabel *summary = nullptr;
    QHBoxLayout *pagesLayout = nullptr;
};

// 右侧 400px 详情抽屉：header / body(可滚动) / footer。
// 由 MainWindow 负责覆盖定位；自身只提供内容与开合动画。
class DetailDrawer final : public QFrame
{
    Q_OBJECT
public:
    explicit DetailDrawer(QWidget *parent = nullptr);

    void setTitle(const QString &text);
    QVBoxLayout *bodyLayout() const;
    QHBoxLayout *footerLayout() const;
    void openDrawer();
    void closeDrawer();
    bool isOpen() const { return opened; }

signals:
    void closed();

private:
    QLabel *title = nullptr;
    QVBoxLayout *body = nullptr;
    QHBoxLayout *footer = nullptr;
    QPointer<QPropertyAnimation> slide;
    bool opened = false;
};

// 轻提示（非模态，不打断操作）。
class Toast final : public QLabel
{
    Q_OBJECT
public:
    explicit Toast(QWidget *parent = nullptr);
    void showMessage(const QString &text, int milliseconds = 1900);

private:
    QTimer *hideTimer = nullptr;
};

} // namespace Library::Presentation

#endif
