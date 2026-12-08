#include "mainwindow.h"
#include <QFormLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QInputDialog>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QVariant>
#include <algorithm>
#include "include/team3_users/accountsecurity.h"
#include "include/team4_statistics/auditpage.h"
#include "include/team4_statistics/noticespage.h"
#include "include/team4_statistics/settingspage.h"
#include "include/team4_statistics/statisticspage.h"

namespace {

// 统一创建按钮和表格，保证三个业务页面的交互风格一致。
QPushButton *createButton(const QString &text)
{
    auto *button = new QPushButton(text);
    button->setMinimumHeight(32);
    return button;
}

QTableWidget *createTable(const QStringList &headers)
{
    auto *table = new QTableWidget;
    table->setColumnCount(headers.size());
    table->setHorizontalHeaderLabels(headers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->horizontalHeader()->setStretchLastSection(true);
    table->verticalHeader()->setVisible(false);
    return table;
}

void setRow(QTableWidget *table, int row, const QStringList &values)
{
    for (int column = 0; column < values.size(); ++column) {
        table->setItem(row, column, new QTableWidgetItem(values.at(column)));
    }
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), userService(readers, workers), workerService(workers, readers),
      statisticsService(books, loans, readers, workers)
{
    // 构造阶段只完成数据准备和登录页创建，主页面在登录成功后按需创建。
    resize(1100, 700);
    setWindowTitle("Books Management System");
    seedData();
    loadData();
    seedAccounts();
    saveData();
    buildLoginPage();
}

void MainWindow::seedData() {
    // 演示数据也是数据库连接失败时的兜底数据，保证 MVP 仍然可以启动。
    books={{1001,"软件工程导论","张海藩","计算机",10,8},{1002,"C++ Primer","Stanley Lippman","计算机",6,4},{1003,"百年孤独","加西亚·马尔克斯","文学",5,5}};
    readers={{1,"张三","本科生","13800000001"},{2,"李四","研究生","13800000002"},{3,"王老师","教师","13800000003"}};
    loans={{1,1001,QDate::currentDate().addDays(-5),QDate::currentDate().addDays(25),{},false},{2,1002,QDate::currentDate().addDays(-40),QDate::currentDate().addDays(-10),{},false}};
}

void MainWindow::loadData()
{
    // 先准备演示数据，再尝试从 MySQL 覆盖加载；这样数据库暂时不可用时仍可演示。
    if (!database.open()) {
        // 连接失败时保留 seedData() 的演示数据，不阻塞界面启动。
        statusBar()->showMessage("数据库连接不可用，当前使用演示数据。", 10000);
        return;
    }
    if (!database.load(books, readers, loans, nextBookId, nextReaderId)) {
        statusBar()->showMessage("业务数据加载失败：" + database.lastError(), 10000);
        return;
    }
    if (books.isEmpty() && readers.isEmpty() && loans.isEmpty()) {
        seedData();
        return;
    }
    if (!database.loadUserAccounts(readers, workers, nextWorkerId)) {
        statusBar()->showMessage("用户和馆员账号加载失败：" + database.lastError(), 10000);
    }
}

void MainWindow::saveData()
{
    if (!database.isReady()) {
        statusBar()->showMessage("数据库不可用，修改仅保存在当前运行中。", 8000);
        return;
    }
    if (!database.save(books, readers, loans)
        || !database.saveUserAccounts(readers, workers)) {
        statusBar()->showMessage("数据保存失败：" + database.lastError(), 10000);
    }
}

void MainWindow::seedAccounts()
{
    nextWorkerId = qMax(nextWorkerId, nextReaderId);
    for (const auto &worker : workers) {
        nextWorkerId = qMax(nextWorkerId, worker.id + 1);
    }

    bool hasAdmin = false;
    for (const auto &worker : workers) {
        if (worker.username == "admin") {
            hasAdmin = true;
            break;
        }
    }
    if (!hasAdmin) {
        Library::Worker admin;
        admin.id = nextWorkerId++;
        admin.employeeNo = "ADMIN-001";
        admin.name = "系统管理员";
        admin.username = "admin";
        admin.role = Library::WorkerRole::Administrator;
        const auto result = workerService.createWorker(admin, "admin");
        if (!result.ok) error(result.message);
    }

    auto reader = std::find_if(readers.begin(), readers.end(),
                               [](const Reader &item) { return item.id == 2; });
    if (reader == readers.end()) {
        Reader demoReader;
        demoReader.id = nextReaderId++;
        demoReader.name = "演示读者";
        demoReader.type = "本科生";
        demoReader.phone = "13800000002";
        demoReader.username = "reader";
        const auto result = userService.createReader(demoReader, "123456");
        if (!result.ok) error(result.message);
    } else if (reader->username.isEmpty()) {
        reader->username = "reader";
        reader->passwordSalt = Library::Team3::AccountSecurity::createSalt();
        reader->passwordHash = Library::Team3::AccountSecurity::hashPassword(
            "123456", reader->passwordSalt);
    }
}

void MainWindow::buildLoginPage() {
    pages = new QStackedWidget(this);
    setCentralWidget(pages);
    auto *p = new QWidget;
    auto *v = new QVBoxLayout(p);
    v->setContentsMargins(260, 100, 260, 100);
    auto *title = new QLabel("Books Management System");
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("font-size: 28px; font-weight: bold; color: #1f4e79;");
    v->addWidget(title);

    auto *box = new QGroupBox("登录");
    auto *form = new QFormLayout(box);
    username = new QLineEdit;
    password = new QLineEdit;
    password->setEchoMode(QLineEdit::Password);
    username->setPlaceholderText("管理员：admin；读者：reader");
    password->setPlaceholderText("管理员：admin；读者：123456");
    form->addRow("用户名", username);
    form->addRow("密码", password);

    auto *loginButton = createButton("登录");
    form->addRow(loginButton);
    v->addWidget(box);

    auto *hint = new QLabel("演示账号：admin / admin，reader / 123456");
    hint->setAlignment(Qt::AlignCenter);
    v->addWidget(hint);
    v->addStretch();
    pages->addWidget(p);
    connect(loginButton, &QPushButton::clicked, this, &MainWindow::login);
    connect(password, &QLineEdit::returnPressed, this, &MainWindow::login);
}

void MainWindow::buildMainPage() {
    // 主界面只创建一次，重复登录时复用已有页面和数据表。
    if (pages->count() > 1) return;

    auto *p = new QWidget;
    auto *v = new QVBoxLayout(p);
    auto *top = new QHBoxLayout;
    userLabel = new QLabel;
    auto *changePassword = createButton("修改本人密码");
    auto *logoutButton = createButton("退出登录");

    top->addWidget(new QLabel("Books Management System"));
    top->addStretch();
    top->addWidget(userLabel);
    top->addWidget(changePassword);
    top->addWidget(logoutButton);
    v->addLayout(top);

    mainTabs = new QTabWidget;
    mainTabs->addTab(booksPage(), "图书管理");
    mainTabs->addTab(readersPage(), "读者管理");
    mainTabs->addTab(loansPage(), "借还管理");
    mainTabs->addTab(workersPage(), "馆员管理");
    mainTabs->addTab(new Library::Team4::StatisticsPage(&statisticsService), "统计看板");
    mainTabs->addTab(new Library::Team4::SettingsPage(&informationService), "系统设置");
    mainTabs->addTab(new Library::Team4::NoticesPage(&noticeService), "公告管理");
    mainTabs->addTab(new Library::Team4::AuditPage(&auditLogService), "操作日志");

    // 切到统计/公告/日志页时自动刷新，保证看到最新数据。
    connect(mainTabs, &QTabWidget::currentChanged, this, [this](int) {
        if (auto *page = qobject_cast<Library::Team4::StatisticsPage *>(mainTabs->currentWidget())) {
            page->refresh();
        }
        if (auto *page = qobject_cast<Library::Team4::NoticesPage *>(mainTabs->currentWidget())) {
            page->refresh();
        }
        if (auto *page = qobject_cast<Library::Team4::AuditPage *>(mainTabs->currentWidget())) {
            page->refresh();
        }
    });
    v->addWidget(mainTabs);

    pages->addWidget(p);
    connect(changePassword, &QPushButton::clicked, this, &MainWindow::changeOwnPassword);
    connect(logoutButton, &QPushButton::clicked, this, &MainWindow::logout);
}

QWidget *MainWindow::booksPage() {
    auto *p = new QWidget;
    auto *v = new QVBoxLayout(p);
    auto *h = new QHBoxLayout;
    bookSearch = new QLineEdit;
    bookSearch->setPlaceholderText("按书名、作者或分类搜索");

    auto *query = createButton("查询");
    auto *add = createButton("新增");
    auto *edit = createButton("编辑");
    auto *remove = createButton("删除");
    bookWriteControls = {add, edit, remove};
    h->addWidget(bookSearch, 1);
    h->addWidget(query); h->addWidget(add); h->addWidget(edit); h->addWidget(remove);
    v->addLayout(h);

    bookTable = createTable({"编号", "书名", "作者", "分类", "总量", "可借"});
    v->addWidget(bookTable);
    connect(query, &QPushButton::clicked, this, &MainWindow::refreshBooks);
    connect(bookSearch, &QLineEdit::returnPressed, this, &MainWindow::refreshBooks);
    connect(add, &QPushButton::clicked, this, &MainWindow::addBook);
    connect(edit, &QPushButton::clicked, this, &MainWindow::editBook);
    connect(remove, &QPushButton::clicked, this, &MainWindow::deleteBook);
    refreshBooks();
    return p;
}

QWidget *MainWindow::readersPage() {
    auto *p = new QWidget;
    auto *v = new QVBoxLayout(p);
    auto *searchRow = new QHBoxLayout;
    readerSearch = new QLineEdit;
    readerSearch->setPlaceholderText("按姓名、类别、电话或账号搜索");
    auto *query = createButton("查询");
    searchRow->addWidget(readerSearch, 1);
    searchRow->addWidget(query);
    v->addLayout(searchRow);

    auto *h = new QHBoxLayout;
    readerNameEdit = new QLineEdit;
    readerTypeEdit = new QLineEdit;
    readerPhoneEdit = new QLineEdit;
    readerUsernameEdit = new QLineEdit;
    readerPasswordEdit = new QLineEdit;
    readerPasswordEdit->setEchoMode(QLineEdit::Password);
    readerNameEdit->setPlaceholderText("姓名");
    readerTypeEdit->setPlaceholderText("类别");
    readerPhoneEdit->setPlaceholderText("电话");
    readerUsernameEdit->setPlaceholderText("登录账号");
    readerPasswordEdit->setPlaceholderText("初始密码");

    auto *add = createButton("新增");
    auto *edit = createButton("编辑");
    auto *enabled = createButton("启用/停用");
    auto *blacklist = createButton("黑名单");
    auto *changePassword = createButton("修改密码");
    h->addWidget(readerNameEdit); h->addWidget(readerTypeEdit);
    h->addWidget(readerPhoneEdit); h->addWidget(readerUsernameEdit);
    h->addWidget(readerPasswordEdit);
    h->addWidget(add); h->addWidget(edit);
    v->addLayout(h);

    auto *actions = new QHBoxLayout;
    actions->addWidget(enabled);
    actions->addWidget(blacklist);
    actions->addWidget(changePassword);
    actions->addStretch();
    v->addLayout(actions);

    readerTable = createTable(
        {"编号", "姓名", "类别", "电话", "账号", "状态", "黑名单", "最后登录"});
    v->addWidget(readerTable);
    connect(add, &QPushButton::clicked, this, &MainWindow::addReader);
    connect(edit, &QPushButton::clicked, this, &MainWindow::editReader);
    connect(query, &QPushButton::clicked, this, &MainWindow::refreshReaders);
    connect(readerSearch, &QLineEdit::returnPressed, this, &MainWindow::refreshReaders);
    connect(enabled, &QPushButton::clicked, this, &MainWindow::toggleReaderEnabled);
    connect(blacklist, &QPushButton::clicked, this, &MainWindow::toggleReaderBlacklist);
    connect(changePassword, &QPushButton::clicked, this, &MainWindow::changeReaderPassword);
    refreshReaders();
    return p;
}

QWidget *MainWindow::workersPage()
{
    auto *p = new QWidget;
    auto *v = new QVBoxLayout(p);
    auto *searchRow = new QHBoxLayout;
    workerSearch = new QLineEdit;
    workerSearch->setPlaceholderText("按工号、姓名、电话或账号搜索");
    auto *query = createButton("查询");
    searchRow->addWidget(workerSearch, 1);
    searchRow->addWidget(query);
    v->addLayout(searchRow);

    auto *form = new QHBoxLayout;
    workerNoEdit = new QLineEdit;
    workerNameEdit = new QLineEdit;
    workerPhoneEdit = new QLineEdit;
    workerUsernameEdit = new QLineEdit;
    workerPasswordEdit = new QLineEdit;
    workerRoleEdit = new QComboBox;
    workerPasswordEdit->setEchoMode(QLineEdit::Password);
    workerNoEdit->setPlaceholderText("工号");
    workerNameEdit->setPlaceholderText("姓名");
    workerPhoneEdit->setPlaceholderText("电话");
    workerUsernameEdit->setPlaceholderText("登录账号");
    workerPasswordEdit->setPlaceholderText("初始密码");
    workerRoleEdit->addItem("馆员", static_cast<int>(Library::WorkerRole::Librarian));
    workerRoleEdit->addItem("管理员", static_cast<int>(Library::WorkerRole::Administrator));
    workerRoleEdit->addItem("统计员", static_cast<int>(Library::WorkerRole::Statistician));
    auto *add = createButton("新增馆员");
    form->addWidget(workerNoEdit);
    form->addWidget(workerNameEdit);
    form->addWidget(workerPhoneEdit);
    form->addWidget(workerUsernameEdit);
    form->addWidget(workerPasswordEdit);
    form->addWidget(workerRoleEdit);
    form->addWidget(add);
    v->addLayout(form);

    auto *actions = new QHBoxLayout;
    auto *edit = createButton("编辑");
    auto *enabled = createButton("启用/停用");
    auto *changePassword = createButton("修改密码");
    actions->addWidget(edit);
    actions->addWidget(enabled);
    actions->addWidget(changePassword);
    actions->addStretch();
    v->addLayout(actions);

    workerTable = createTable(
        {"编号", "工号", "姓名", "电话", "账号", "角色", "状态", "最后登录"});
    v->addWidget(workerTable);
    connect(query, &QPushButton::clicked, this, &MainWindow::refreshWorkers);
    connect(workerSearch, &QLineEdit::returnPressed, this, &MainWindow::refreshWorkers);
    connect(add, &QPushButton::clicked, this, &MainWindow::addWorker);
    connect(edit, &QPushButton::clicked, this, &MainWindow::editWorker);
    connect(enabled, &QPushButton::clicked, this, &MainWindow::toggleWorkerEnabled);
    connect(changePassword, &QPushButton::clicked, this, &MainWindow::changeWorkerPassword);
    refreshWorkers();
    return p;
}

QWidget *MainWindow::loansPage() {
    auto *p = new QWidget;
    auto *v = new QVBoxLayout(p);
    auto *h = new QHBoxLayout;
    borrowReader = new QLineEdit;
    borrowBookEdit = new QLineEdit;
    borrowReader->setPlaceholderText("读者编号");
    borrowBookEdit->setPlaceholderText("图书编号");

    auto *borrow = createButton("借书");
    auto *returnButton = createButton("还书");
    auto *refresh = createButton("刷新");
    h->addWidget(borrowReader); h->addWidget(borrowBookEdit);
    h->addWidget(borrow); h->addWidget(returnButton); h->addWidget(refresh);
    h->addStretch();
    v->addLayout(h);

    loanTable = createTable({"读者", "图书", "借书日期", "应还日期", "状态"});
    v->addWidget(loanTable);
    connect(borrow, &QPushButton::clicked, this, &MainWindow::borrowBook);
    connect(returnButton, &QPushButton::clicked, this, &MainWindow::returnBook);
    connect(refresh, &QPushButton::clicked, this, &MainWindow::refreshLoans);
    refreshLoans();
    return p;
}

void MainWindow::login()
{
    const auto user = username->text().trimmed();
    const auto pass = password->text();
    Library::Session session;
    bool authenticated = false;
    for (const auto &reader : readers) {
        if (reader.username.compare(user, Qt::CaseInsensitive) != 0) continue;
        if (!reader.enabled || reader.blacklisted) {
            error("该读者账号已停用或被列入黑名单。");
            return;
        }
        if (!Library::Team3::AccountSecurity::verifyPassword(
                pass, reader.passwordSalt, reader.passwordHash)) {
            break;
        }
        session.userId = reader.id;
        session.username = reader.username;
        session.displayName = reader.name;
        session.client = Library::ClientType::User;
        session.role = Library::WorkerRole::Reader;
        authenticated = true;
        userService.recordReaderLogin(reader.id, QDateTime::currentDateTime());
        break;
    }

    if (!authenticated) {
        for (const auto &worker : workers) {
            if (worker.username.compare(user, Qt::CaseInsensitive) != 0) continue;
            if (!worker.enabled) {
                error("该馆员账号已停用。");
                return;
            }
            if (!Library::Team3::AccountSecurity::verifyPassword(
                    pass, worker.passwordSalt, worker.passwordHash)) {
                break;
            }
            session.userId = worker.id;
            session.username = worker.username;
            session.displayName = worker.name;
            session.client = Library::ClientType::Manager;
            session.role = worker.role;
            authenticated = true;
            workerService.recordWorkerLogin(worker.id, QDate::currentDate());
            break;
        }
    }

    if (!authenticated) {
        error("用户名或密码错误。演示账号：admin/admin，reader/123456。");
        return;
    }

    appContext.setSession(session);
    audit(QStringLiteral("登录"), session.username);

    buildMainPage();
    userLabel->setText(QString("当前端：%1 | 用户：%2")
                           .arg(session.client == Library::ClientType::Manager
                                    ? "Manager"
                                    : "User",
                                session.displayName));
    mainTabs->setTabEnabled(0, true);
    mainTabs->setTabEnabled(1, session.canManageReaders());
    mainTabs->setTabEnabled(2, session.role != Library::WorkerRole::Statistician);
    mainTabs->setTabEnabled(3, session.canManageWorkers());
    mainTabs->setTabEnabled(4, session.canViewStatistics());
    mainTabs->setTabEnabled(5, session.canManageWorkers());
    mainTabs->setTabEnabled(6, session.canManageWorkers());
    mainTabs->setTabEnabled(7, session.canManageWorkers());
    const bool readerSession = session.role == Library::WorkerRole::Reader;
    for (auto *control : bookWriteControls) {
        control->setEnabled(session.canManageBooks());
    }
    borrowReader->setText(readerSession ? QString::number(session.userId) : QString());
    borrowReader->setReadOnly(readerSession);
    refreshLoans();
    saveData();
    pages->setCurrentIndex(1);
}

void MainWindow::logout()
{
    audit(QStringLiteral("退出登录"), appContext.session().username);
    appContext.logout();
    username->clear();
    password->clear();
    pages->setCurrentIndex(0);
}

void MainWindow::changeOwnPassword()
{
    const auto session = appContext.session();
    bool accepted = false;
    const auto currentPassword = QInputDialog::getText(
        this, "修改本人密码", "当前密码：", QLineEdit::Password, {}, &accepted);
    if (!accepted) return;
    const auto newPassword = QInputDialog::getText(
        this, "修改本人密码", "新密码（至少 5 个字符）：",
        QLineEdit::Password, {}, &accepted);
    if (!accepted) return;

    Library::OperationResult result;
    if (session.role == Library::WorkerRole::Reader) {
        auto reader = std::find_if(readers.begin(), readers.end(),
                                    [&session](const Reader &item) {
                                        return item.id == session.userId;
                                    });
        if (reader == readers.end()
            || !Library::Team3::AccountSecurity::verifyPassword(
                currentPassword, reader->passwordSalt, reader->passwordHash)) {
            error("当前密码不正确。");
            return;
        }
        result = userService.changeReaderPassword(session.userId, newPassword);
    } else {
        auto worker = std::find_if(workers.begin(), workers.end(),
                                    [&session](const Library::Worker &item) {
                                        return item.id == session.userId;
                                    });
        if (worker == workers.end()
            || !Library::Team3::AccountSecurity::verifyPassword(
                currentPassword, worker->passwordSalt, worker->passwordHash)) {
            error("当前密码不正确。");
            return;
        }
        result = workerService.changeWorkerPassword(session.userId, newPassword);
    }

    if (!result.ok) error(result.message);
    else saveData();
}

Book *MainWindow::selectedBook()
{
    if (!bookTable || bookTable->currentRow() < 0) {
        return nullptr;
    }

    const int id = bookTable->item(bookTable->currentRow(), 0)->text().toInt();
    for (auto &book : books) {
        if (book.id == id) {
            return &book;
        }
    }
    return nullptr;
}

Reader *MainWindow::selectedReader()
{
    if (!readerTable || readerTable->currentRow() < 0) {
        return nullptr;
    }

    const int id = readerTable->item(readerTable->currentRow(), 0)->text().toInt();
    for (auto &reader : readers) {
        if (reader.id == id) {
            return &reader;
        }
    }
    return nullptr;
}

Library::Worker *MainWindow::selectedWorker()
{
    if (!workerTable || workerTable->currentRow() < 0) {
        return nullptr;
    }

    const int id = workerTable->item(workerTable->currentRow(), 0)->text().toInt();
    for (auto &worker : workers) {
        if (worker.id == id) {
            return &worker;
        }
    }
    return nullptr;
}

Loan *MainWindow::selectedLoan()
{
    if (!loanTable || loanTable->currentRow() < 0) {
        return nullptr;
    }

    auto *readerItem = loanTable->item(loanTable->currentRow(), 0);
    auto *bookItem = loanTable->item(loanTable->currentRow(), 1);
    const int readerId = readerItem->data(Qt::UserRole).toInt();
    const int bookId = bookItem->data(Qt::UserRole).toInt();

    for (auto &loan : loans) {
        if (loan.readerId == readerId && loan.bookId == bookId && !loan.returned) {
            return &loan;
        }
    }
    return nullptr;
}

void MainWindow::refreshBooks()
{
    // 每次刷新先清空表格，再按当前搜索条件重新生成可见行。
    // 查询只过滤当前内存数据，修改后的数据会在操作完成时同步到数据库。
    bookTable->setRowCount(0);
    const auto query = bookSearch ? bookSearch->text().trimmed() : QString();

    for (const auto &book : books) {
        const auto searchable = QStringList{
            book.title, book.author, book.category
        }.join(" ");
        if (!query.isEmpty() && !searchable.contains(query, Qt::CaseInsensitive)) {
            continue;
        }

        const int row = bookTable->rowCount();
        bookTable->insertRow(row);
        setRow(bookTable, row, {
            QString::number(book.id), book.title, book.author, book.category,
            QString::number(book.total), QString::number(book.available)
        });
    }
}

void MainWindow::refreshReaders()
{
    if (!readerTable) return;
    readerTable->setRowCount(0);
    const auto query = readerSearch ? readerSearch->text().trimmed() : QString();
    for (const auto &reader : userService.searchReaders(query)) {
        const int row = readerTable->rowCount();
        readerTable->insertRow(row);
        setRow(readerTable, row, {
            QString::number(reader.id), reader.name, reader.type, reader.phone,
            reader.username, reader.enabled ? "启用" : "停用",
            reader.blacklisted ? "是" : "否",
            reader.lastLogin.isValid()
                ? reader.lastLogin.toString("yyyy-MM-dd HH:mm")
                : "从未登录"
        });
    }
}

void MainWindow::refreshWorkers()
{
    if (!workerTable) return;
    workerTable->setRowCount(0);
    const auto query = workerSearch ? workerSearch->text().trimmed() : QString();
    for (const auto &worker : workerService.searchWorkers(query)) {
        QString role;
        switch (worker.role) {
        case Library::WorkerRole::Administrator: role = "管理员"; break;
        case Library::WorkerRole::Statistician: role = "统计员"; break;
        case Library::WorkerRole::Librarian: role = "馆员"; break;
        case Library::WorkerRole::Reader: role = "读者"; break;
        }
        const int row = workerTable->rowCount();
        workerTable->insertRow(row);
        setRow(workerTable, row, {
            QString::number(worker.id), worker.employeeNo, worker.name, worker.phone,
            worker.username, role, worker.enabled ? "启用" : "停用",
            worker.lastLoginDate.isValid()
                ? worker.lastLoginDate.toString("yyyy-MM-dd")
                : "从未登录"
        });
    }
}

void MainWindow::refreshLoans()
{
    // 表格中的 UserRole 保存真实 ID，避免从“编号 - 名称”显示文本反向解析。
    if (!loanTable) return;
    loanTable->setRowCount(0);
    for (const auto &loan : loans) {
        if (appContext.isLoggedIn()
            && appContext.session().role == Library::WorkerRole::Reader
            && loan.readerId != appContext.session().userId) {
            continue;
        }
        const int row = loanTable->rowCount();
        loanTable->insertRow(row);

        auto *readerItem = new QTableWidgetItem(readerName(loan.readerId));
        readerItem->setData(Qt::UserRole, loan.readerId);
        auto *bookItem = new QTableWidgetItem(bookTitle(loan.bookId));
        bookItem->setData(Qt::UserRole, loan.bookId);

        loanTable->setItem(row, 0, readerItem);
        loanTable->setItem(row, 1, bookItem);
        loanTable->setItem(row, 2, new QTableWidgetItem(
            loan.borrowDate.toString("yyyy-MM-dd")));
        loanTable->setItem(row, 3, new QTableWidgetItem(
            loan.dueDate.toString("yyyy-MM-dd")));

        // 逾期状态由应还日期实时计算，不额外存储，避免状态过期。
        const auto status = loan.returned
                                ? "已归还"
                                : (loan.dueDate < QDate::currentDate()
                                       ? "已超期"
                                       : "借阅中");
        loanTable->setItem(row, 4, new QTableWidgetItem(status));
    }
}

void MainWindow::addBook()
{
    bool accepted = false;
    const auto title = QInputDialog::getText(
        this, "新增图书", "书名：", QLineEdit::Normal, {}, &accepted);
    if (!accepted || title.trimmed().isEmpty()) return;

    const auto author = QInputDialog::getText(
        this, "新增图书", "作者：", QLineEdit::Normal, {}, &accepted);
    if (!accepted) return;

    const auto category = QInputDialog::getText(
        this, "新增图书", "分类：", QLineEdit::Normal, "其他", &accepted);
    if (!accepted) return;

    const int total = QInputDialog::getInt(
        this, "新增图书", "数量：", 1, 1, 9999, 1, &accepted);
    if (!accepted) return;

    books.append({nextBookId++, title.trimmed(), author.trimmed(),
                  category.trimmed(), total, total});
    audit(QStringLiteral("新增图书"), title.trimmed());
    saveData();
    refreshBooks();
}

void MainWindow::editBook()
{
    auto *book = selectedBook();
    if (!book) {
        error("请先选择图书。");
        return;
    }

    bool accepted = false;
    const auto title = QInputDialog::getText(
        this, "编辑图书", "书名：", QLineEdit::Normal, book->title, &accepted);
    if (!accepted || title.trimmed().isEmpty()) return;

    const int borrowed = book->total - book->available;
    const int total = QInputDialog::getInt(
        this, "编辑图书", "总数量：", book->total, borrowed, 9999, 1, &accepted);
    if (!accepted) return;

    book->title = title.trimmed();
    book->total = total;
    book->available = total - borrowed;
    saveData();
    refreshBooks();
}

void MainWindow::deleteBook()
{
    auto *book = selectedBook();
    if (!book) {
        error("请先选择图书。");
        return;
    }

    for (const auto &loan : loans) {
        if (loan.bookId == book->id && !loan.returned) {
            error("该图书仍有未归还借阅，不能删除。");
            return;
        }
    }

    // 当前数据库层不做物理删除，防止破坏已有借阅历史。
    error("MVP 为保护历史借阅数据暂不支持物理删除图书。");
}

void MainWindow::addReader()
{
    while (std::any_of(workers.cbegin(), workers.cend(),
                       [this](const Library::Worker &worker) {
                           return worker.id == nextReaderId;
                       })) {
        ++nextReaderId;
    }
    Reader reader;
    reader.id = nextReaderId;
    reader.name = readerNameEdit->text().trimmed();
    reader.type = readerTypeEdit->text().trimmed().isEmpty()
                      ? "本科生" : readerTypeEdit->text().trimmed();
    reader.phone = readerPhoneEdit->text().trimmed();
    reader.username = readerUsernameEdit->text().trimmed();
    const auto result = userService.createReader(reader, readerPasswordEdit->text());
    if (!result.ok) {
        error(result.message);
        return;
    }
    ++nextReaderId;
    saveData();

    readerNameEdit->clear();
    readerTypeEdit->clear();
    readerPhoneEdit->clear();
    readerUsernameEdit->clear();
    readerPasswordEdit->clear();
    refreshReaders();
}

void MainWindow::editReader()
{
    auto *reader = selectedReader();
    if (!reader) {
        error("请先选择读者。");
        return;
    }

    bool accepted = false;
    Reader updated = *reader;
    updated.name = QInputDialog::getText(
        this, "编辑读者", "姓名：", QLineEdit::Normal, reader->name, &accepted);
    if (!accepted) return;
    updated.type = QInputDialog::getText(
        this, "编辑读者", "类别：", QLineEdit::Normal, reader->type, &accepted);
    if (!accepted) return;
    updated.phone = QInputDialog::getText(
        this, "编辑读者", "电话：", QLineEdit::Normal, reader->phone, &accepted);
    if (!accepted) return;
    updated.username = QInputDialog::getText(
        this, "编辑读者", "登录账号：", QLineEdit::Normal, reader->username, &accepted);
    if (!accepted) return;

    const auto result = userService.saveReader(updated);
    if (!result.ok) {
        error(result.message);
        return;
    }
    saveData();
    refreshReaders();
    refreshLoans();
}

void MainWindow::toggleReaderEnabled()
{
    auto *reader = selectedReader();
    if (!reader) {
        error("请先选择读者。");
        return;
    }
    const auto result = userService.setReaderEnabled(reader->id, !reader->enabled);
    if (!result.ok) error(result.message);
    else saveData();
    refreshReaders();
}

void MainWindow::toggleReaderBlacklist()
{
    auto *reader = selectedReader();
    if (!reader) {
        error("请先选择读者。");
        return;
    }
    const auto result = userService.setReaderBlacklisted(reader->id, !reader->blacklisted);
    if (!result.ok) error(result.message);
    else saveData();
    refreshReaders();
}

void MainWindow::changeReaderPassword()
{
    auto *reader = selectedReader();
    if (!reader) {
        error("请先选择读者。");
        return;
    }
    bool accepted = false;
    const auto value = QInputDialog::getText(
        this, "修改读者密码", "新密码（至少 5 个字符）：",
        QLineEdit::Password, {}, &accepted);
    if (!accepted) return;
    const auto result = userService.changeReaderPassword(reader->id, value);
    if (!result.ok) error(result.message);
    else saveData();
}

void MainWindow::addWorker()
{
    while (std::any_of(readers.cbegin(), readers.cend(),
                       [this](const Reader &reader) {
                           return reader.id == nextWorkerId;
                       })) {
        ++nextWorkerId;
    }
    Library::Worker worker;
    worker.id = nextWorkerId;
    worker.employeeNo = workerNoEdit->text().trimmed();
    worker.name = workerNameEdit->text().trimmed();
    worker.phone = workerPhoneEdit->text().trimmed();
    worker.username = workerUsernameEdit->text().trimmed();
    worker.role = static_cast<Library::WorkerRole>(workerRoleEdit->currentData().toInt());
    const auto result = workerService.createWorker(worker, workerPasswordEdit->text());
    if (!result.ok) {
        error(result.message);
        return;
    }
    ++nextWorkerId;
    saveData();
    workerNoEdit->clear();
    workerNameEdit->clear();
    workerPhoneEdit->clear();
    workerUsernameEdit->clear();
    workerPasswordEdit->clear();
    refreshWorkers();
}

void MainWindow::editWorker()
{
    auto *worker = selectedWorker();
    if (!worker) {
        error("请先选择馆员。");
        return;
    }

    bool accepted = false;
    auto updated = *worker;
    updated.employeeNo = QInputDialog::getText(
        this, "编辑馆员", "工号：", QLineEdit::Normal, worker->employeeNo, &accepted);
    if (!accepted) return;
    updated.name = QInputDialog::getText(
        this, "编辑馆员", "姓名：", QLineEdit::Normal, worker->name, &accepted);
    if (!accepted) return;
    updated.phone = QInputDialog::getText(
        this, "编辑馆员", "电话：", QLineEdit::Normal, worker->phone, &accepted);
    if (!accepted) return;
    updated.username = QInputDialog::getText(
        this, "编辑馆员", "登录账号：", QLineEdit::Normal, worker->username, &accepted);
    if (!accepted) return;

    const QStringList roles = {"馆员", "管理员", "统计员"};
    const int currentRole = worker->role == Library::WorkerRole::Administrator
                                ? 1
                                : worker->role == Library::WorkerRole::Statistician ? 2 : 0;
    const auto role = QInputDialog::getItem(
        this, "编辑馆员", "角色：", roles, currentRole, false, &accepted);
    if (!accepted) return;
    updated.role = role == "管理员" ? Library::WorkerRole::Administrator
                    : role == "统计员" ? Library::WorkerRole::Statistician
                                        : Library::WorkerRole::Librarian;

    const auto result = workerService.saveWorker(updated);
    if (!result.ok) {
        error(result.message);
        return;
    }
    saveData();
    refreshWorkers();
}

void MainWindow::toggleWorkerEnabled()
{
    auto *worker = selectedWorker();
    if (!worker) {
        error("请先选择馆员。");
        return;
    }
    if (worker->id == appContext.session().userId) {
        error("不能停用当前登录的馆员账号。");
        return;
    }
    const auto result = workerService.setWorkerEnabled(worker->id, !worker->enabled);
    if (!result.ok) error(result.message);
    else saveData();
    refreshWorkers();
}

void MainWindow::changeWorkerPassword()
{
    auto *worker = selectedWorker();
    if (!worker) {
        error("请先选择馆员。");
        return;
    }
    bool accepted = false;
    const auto value = QInputDialog::getText(
        this, "修改馆员密码", "新密码（至少 5 个字符）：",
        QLineEdit::Password, {}, &accepted);
    if (!accepted) return;
    const auto result = workerService.changeWorkerPassword(worker->id, value);
    if (!result.ok) error(result.message);
    else saveData();
}

void MainWindow::borrowBook()
{
    // 借书前依次校验读者、图书、库存和重复借阅，确保库存不会出现负数。
    const int readerId = borrowReader->text().toInt();
    const int bookId = borrowBookEdit->text().toInt();
    Reader *reader = nullptr;
    Book *book = nullptr;

    for (auto &item : readers) {
        if (item.id == readerId) {
            reader = &item;
            break;
        }
    }
    for (auto &item : books) {
        if (item.id == bookId) {
            book = &item;
            break;
        }
    }

    if (!reader) { error("读者不存在。"); return; }
    if (appContext.session().role == Library::WorkerRole::Reader
        && readerId != appContext.session().userId) {
        error("读者只能为本人办理借阅。");
        return;
    }
    if (!reader->enabled || reader->blacklisted) {
        error("该读者账号已停用或被列入黑名单，不能借书。");
        return;
    }
    if (!book) { error("图书不存在。"); return; }
    if (book->available <= 0) { error("图书暂无库存。"); return; }

    for (const auto &loan : loans) {
        if (loan.readerId == readerId && loan.bookId == bookId && !loan.returned) {
            error("该读者已借阅此书。");
            return;
        }
    }

    loans.append({readerId, bookId, QDate::currentDate(),
                  QDate::currentDate().addDays(30), {}, false});
    --book->available;
    audit(QStringLiteral("借书"), readerName(readerId) + " -> " + bookTitle(bookId));
    saveData();
    refreshBooks();
    refreshLoans();
}

void MainWindow::returnBook()
{
    // 归还通过标记记录完成，同时恢复对应图书的可借数量。
    auto *loan = selectedLoan();
    if (!loan) {
        error("请先选择借阅中的记录。");
        return;
    }

    loan->returned = true;
    loan->returnDate = QDate::currentDate();
    for (auto &book : books) {
        if (book.id == loan->bookId) {
            ++book.available;
            break;
        }
    }

    audit(QStringLiteral("还书"), readerName(loan->readerId) + " -> " + bookTitle(loan->bookId));
    saveData();
    refreshBooks();
    refreshLoans();
}

void MainWindow::audit(const QString &action, const QString &detail)
{
    auditLogService.record(appContext.session().displayName, action, detail);
}

QString MainWindow::bookTitle(int id) const
{
    for (const auto &book : books) {
        if (book.id == id) {
            return QString::number(id) + " - " + book.title;
        }
    }
    return "未知图书";
}

QString MainWindow::readerName(int id) const
{
    for (const auto &reader : readers) {
        if (reader.id == id) {
            return QString::number(id) + " - " + reader.name;
        }
    }
    return "未知读者";
}

void MainWindow::error(const QString &message)
{
    QMessageBox::warning(this, "操作提示", message);
}
