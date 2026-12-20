#ifndef LIBRARY_TEAM1_BOOKSERVICE_H
#define LIBRARY_TEAM1_BOOKSERVICE_H

// 队员 1：图书与分类管理。
// 负责 Book、Kind（以及可选的 book_copies 实体副本表）的增删改查和分类筛选。
// 不负责借还书，不直接修改 MainWindow。
//
// 设计说明：
//   1. 服务先校验业务数据，再委托 LibraryDatabase 以单条事务持久化，
//      数据库提交成功后才更新 MainWindow 持有的内存列表。
//   2. 页面和服务层不写 SQL，所有数据库语句统一由 database 层维护。
//   3. 库存规则：available = total - 已借出册数，任何编辑都不能把总量改到小于已借出册数。
//   4. 下架规则：只要还有未归还的副本就不允许下架或删除，避免借阅记录指向不可见图书。

#include "../common/library_api.h"

#include <QStringList>

class LibraryDatabase;

namespace Library::Team1 {

// 图书查询条件。空字段表示不限制，供图书管理页的工具栏使用。
struct BookQuery {
    QString keyword;                 //书名、作者、分类、编号的模糊匹配
    QString kindName;                //分类名称，空字符串表示“全部分类”
    bool onlyAvailable = false;      //只看可借（available > 0）
    bool includeArchived = false;    //是否包含已下架图书
};

// 馆藏汇总：用于页面底部的“品种 / 册数 / 可借”统计。
// 只统计未下架图书，已下架图书单独计数。
struct StockSummary {
    int titles = 0;          //在架品种数
    int totalCopies = 0;     //在架总册数
    int availableCopies = 0; //在架可借册数
    int archivedTitles = 0;  //已下架品种数

    int borrowedCopies() const { return totalCopies - availableCopies; }
};

// 图书服务：新增、编辑、查询、详情、下架、删除。
class BookService : public IBookService
{
public:
    explicit BookService(QList<Book> &books, QList<Kind> &kinds);

    // IBookService 接口。searchBooks(keyword) 不包含已下架图书。
    QList<Book> searchBooks(const QString &keyword = {}) const override;
    OperationResult addBook(const Book &book) override;
    OperationResult updateBook(const Book &book) override;
    OperationResult removeBook(int bookId) override;

    // 图书管理页使用的完整查询：关键字 + 分类 + 可借 + 是否包含下架。
    QList<Book> searchBooks(const BookQuery &query) const;

    // 下架 / 恢复上架。
    OperationResult archiveBook(int bookId);
    OperationResult restoreBook(int bookId);

    // 详情展示使用：按编号查找，找不到返回 nullptr。
    // 注意：返回的是列表内部元素的指针，调用 addBook/removeBook 后应立即重新查询，不要长期保存。
    const Book *findBook(int bookId) const;
    Book *findBook(int bookId);

    StockSummary summary() const; //图书总量与可借数量汇总

    int nextBookId() const; //下一个可用编号，供页面提示使用

    // 现有图书中出现过的分类（包含 kinds 表中没有登记的历史分类），用于筛选下拉框。
    QStringList categoryOptions() const;
    void setDatabase(LibraryDatabase *database) { this->database = database; }

private:
    // 新增/编辑前的统一校验：书名、总量、分类。
    OperationResult validate(const Book &book, bool isNew) const;

    QList<Book> &books;
    QList<Kind> &kinds;
    LibraryDatabase *database = nullptr;
};

// 分类服务：新增、编辑、停用、启用、删除，以及分类下的图书数量统计。
class KindService : public IKindService
{
public:
    explicit KindService(QList<Kind> &kinds, QList<Book> &books);

    QList<Kind> listKinds(bool enabledOnly = false) const override;
    OperationResult saveKind(const Kind &kind) override; //id <= 0 表示新增，自动分配编号
    OperationResult disableKind(int kindId) override;

    OperationResult enableKind(int kindId);           //恢复启用
    OperationResult removeKind(int kindId);           //仅当分类下没有图书时允许删除

    const Kind *findKind(int kindId) const;
    const Kind *findKindByName(const QString &name) const;

    // 分类下未下架的图书品种数（页面的“图书数”列）。
    int bookCount(const QString &kindName) const;

    int nextKindId() const;
    void setDatabase(LibraryDatabase *database) { this->database = database; }

private:
    QList<Kind> &kinds;
    QList<Book> &books;
    LibraryDatabase *database = nullptr;
};

} // namespace Library::Team1

#endif // LIBRARY_TEAM1_BOOKSERVICE_H
