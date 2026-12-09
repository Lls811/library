#ifndef LIBRARY_TEAM1_KINDPAGE_H
#define LIBRARY_TEAM1_KINDPAGE_H

// 队员 1：分类（Kinds）管理页面。
// 支持新增、编辑、停用/启用和删除分类，并显示每个分类下的图书数量。
// 队长在 mainwindow.cpp 中通过 tabs->addTab(new KindPage(kindService), "分类管理") 集成。

#include "bookservice.h"

#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

namespace Library::Team1 {

class KindPage : public QWidget
{
    Q_OBJECT

public:
    explicit KindPage(KindService &kindService, QWidget *parent = nullptr);

    void setManagementEnabled(bool enabled);

public slots:
    void refresh();

signals:
    void kindsChanged(); //分类被修改，图书管理页需要刷新筛选下拉框
    void statusMessage(const QString &message);

private slots:
    void saveKind();
    void disableSelected();
    void enableSelected();
    void removeSelected();
    void clearForm();
    void loadSelected();
    void updateButtons();

private:
    int selectedKindId() const;
    void selectKind(int kindId);
    void fillTable(const QList<Kind> &rows);
    void updateSummary();
    void updateModeLabel();
    void showResult(const OperationResult &result);
    bool confirm(const QString &title, const QString &text);

    KindService &kindService;

    QLineEdit *codeEdit = nullptr;
    QLineEdit *nameEdit = nullptr;
    QLineEdit *descriptionEdit = nullptr;
    QLabel *modeLabel = nullptr;
    QLabel *summaryLabel = nullptr;
    QLabel *statusLabel = nullptr;
    QTableWidget *table = nullptr;
    QPushButton *saveButton = nullptr;
    QPushButton *clearButton = nullptr;
    QPushButton *disableButton = nullptr;
    QPushButton *enableButton = nullptr;
    QPushButton *removeButton = nullptr;

    int editingKindId = 0; //0 表示当前是“新增分类”模式
    bool managementEnabled = true;
};

} // namespace Library::Team1

#endif // LIBRARY_TEAM1_KINDPAGE_H
