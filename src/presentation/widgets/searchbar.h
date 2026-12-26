#ifndef LIBRARY_PRESENTATION_WIDGETS_SEARCHBAR_H
#define LIBRARY_PRESENTATION_WIDGETS_SEARCHBAR_H

#include <QFrame>
#include <QVariantMap>

class QComboBox;
class QLineEdit;
class QPushButton;

namespace Library::Presentation {

// SearchBar：34px 搜索框 + 注入式筛选下拉 + 主色查询 + 灰色重置。
// 只发出意图信号，不执行业务查询。
class SearchBar final : public QFrame
{
    Q_OBJECT
public:
    struct Filter {
        QString key;
        QString label;
        QStringList options;
    };

    explicit SearchBar(QWidget *parent = nullptr);

    void setPlaceholder(const QString &text);
    void setFilters(const QList<Filter> &filters);
    void setKeyword(const QString &keyword);
    void setValues(const QVariantMap &values);
    QVariantMap values() const;
    QString keyword() const;

signals:
    void queryRequested(const QVariantMap &criteria);
    void resetRequested();

private:
    QLineEdit *edit = nullptr;
    QPushButton *queryButton = nullptr;
    QPushButton *resetButton = nullptr;
    QList<QComboBox *> filterCombos;
    QStringList filterKeys;
};

} // namespace Library::Presentation

#endif
