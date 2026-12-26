#ifndef LIBRARY_PRESENTATION_WIDGETS_CONFIRMDIALOG_H
#define LIBRARY_PRESENTATION_WIDGETS_CONFIRMDIALOG_H

#include <QDialog>

namespace Library::Presentation {

// 删除 / 归还 / 重置密码 / 停用等危险操作统一二次确认。
class ConfirmDialog final : public QDialog
{
    Q_OBJECT
public:
    static bool ask(QWidget *parent, const QString &title, const QString &text,
                    const QString &confirmText = QStringLiteral("确认"),
                    bool danger = true);
};

} // namespace Library::Presentation

#endif
