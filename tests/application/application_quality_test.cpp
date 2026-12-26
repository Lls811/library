#include <QtTest>

#include "application/AuditApplicationService.h"
#include "application/AuthApplicationService.h"
#include "application/BookApplicationService.h"
#include "application/DashboardApplicationService.h"
#include "application/LoanApplicationService.h"
#include "application/NoticeApplicationService.h"
#include "application/NotificationApplicationService.h"
#include "application/SettingsApplicationService.h"
#include "application/StatisticsApplicationService.h"
#include "application/UserApplicationService.h"
#include "tests/support/inmemorystore.h"

using namespace Library;
using namespace Library::Application;

namespace {

Session makeSession(WorkerRole role, int userId = 1, bool superAdmin = false)
{
    Session session;
    session.authenticated = true;
    session.userId = userId;
    session.username = role == WorkerRole::Reader ? QStringLiteral("reader")
                                                  : QStringLiteral("staff");
    session.displayName = session.username;
    session.role = role;
    session.isSuperAdmin = superAdmin;
    return session;
}

class FaultyStore final : public InMemoryStore
{
public:
    bool failBooks = false;
    bool failLoans = false;
    bool failNotices = false;
    bool failStatisticsLoans = false;

    OperationResult list(QList<Book> &out) const override
    {
        if (failBooks) return OperationResult::failure(QStringLiteral("图书仓储不可用。"), ErrorCode::Unavailable);
        return InMemoryStore::list(out);
    }

    OperationResult list(int readerId, const PageRequest &page, PageResult<Loan> &result) const override
    {
        if (failLoans) return OperationResult::failure(QStringLiteral("借阅仓储不可用。"), ErrorCode::Unavailable);
        return InMemoryStore::list(readerId, page, result);
    }

    OperationResult list(const PageRequest &page, PageResult<NoticeRecord> &result) const override
    {
        if (failNotices) return OperationResult::failure(QStringLiteral("公告仓储不可用。"), ErrorCode::Unavailable);
        return InMemoryStore::list(page, result);
    }

    OperationResult loadLoans(QList<Loan> &out) const override
    {
        if (failStatisticsLoans) return OperationResult::failure(QStringLiteral("统计读取失败。"), ErrorCode::Unavailable);
        return InMemoryStore::loadLoans(out);
    }
};

Book makeBook(int id, const QString &title, const QString &category, int total, int available)
{
    Book book;
    book.id = id;
    book.title = title;
    book.author = QStringLiteral("作者");
    book.category = category;
    book.total = total;
    book.available = available;
    return book;
}

} // namespace

class ApplicationQualityTest : public QObject
{
    Q_OBJECT
private slots:
    void writesRequireAuthenticatedAuthorizedActor();
    void readerPasswordSelfServiceAndSelfDisableRules();
    void readFailuresPropagateThroughQueryResults();
    void paginationLoadsAllPagesAndDoesNotTruncateBooks();
    void loanQueriesAreScopedToReaderAndRejectWrongRoles();
    void dashboardSnapshotIsComputedInApplicationLayer();
    void notificationsApplyVisibilityAndDueDateRules();
    void dueReminderPublishingIsRestrictedToLibrarian();
    void blacklistEnforcedByApplicationLayerAndSynchronized();
};

void ApplicationQualityTest::writesRequireAuthenticatedAuthorizedActor()
{
    InMemoryStore store;
    AuthApplicationService auth(store);
    BookApplicationService books(store, store, auth);
    SettingsApplicationService settings(store, auth);
    NoticeApplicationService notices(store, auth);
    AuditApplicationService audit(store, auth);

    const Session anonymous;
    const Session reader = makeSession(WorkerRole::Reader, 1);
    const Session librarian = makeSession(WorkerRole::Librarian, 10001);
    const Session administrator = makeSession(WorkerRole::Administrator, 10000);
    const Book book = makeBook(10, QStringLiteral("三体"), QStringLiteral("科幻"), 2, 2);

    QCOMPARE(books.addBook(anonymous, book).code, ErrorCode::Unauthenticated);
    QCOMPARE(books.addBook(reader, book).code, ErrorCode::Forbidden);
    QCOMPARE(books.addBook(administrator, book).code, ErrorCode::Forbidden);
    QVERIFY(books.addBook(librarian, book).ok);

    SystemInformation information;
    information.libraryName = QStringLiteral("测试图书馆");
    QCOMPARE(settings.updateInformation(reader, information).code, ErrorCode::Forbidden);
    QCOMPARE(settings.updateInformation(librarian, information).code, ErrorCode::Forbidden);
    QVERIFY(settings.updateInformation(administrator, information).ok);

    QCOMPARE(notices.add(librarian, QStringLiteral("公告"), QStringLiteral("正文")).code,
             ErrorCode::Forbidden);
    QVERIFY(notices.add(administrator, QStringLiteral("公告"), QStringLiteral("正文")).ok);

    QVERIFY(audit.record(reader, QStringLiteral("借书"), QStringLiteral("详情")).ok);
    QCOMPARE(store.audits.size(), 1);
    QCOMPARE(store.audits.first().operatorName, reader.displayName);
    QCOMPARE(audit.clear(reader).code, ErrorCode::Forbidden);
    QCOMPARE(audit.clear(librarian).code, ErrorCode::Forbidden);
    QVERIFY(audit.clear(administrator).ok);
    QVERIFY(store.audits.isEmpty());
}

void ApplicationQualityTest::readerPasswordSelfServiceAndSelfDisableRules()
{
    InMemoryStore store;
    AuthApplicationService auth(store);
    UserApplicationService users(store, store, auth);
    const Session superAdmin = makeSession(WorkerRole::Administrator, 10000, true);
    const Session administrator = makeSession(WorkerRole::Administrator, 10002);
    const Session librarian = makeSession(WorkerRole::Librarian, 10001);
    const Session reader = makeSession(WorkerRole::Reader, 1);
    const Session otherReader = makeSession(WorkerRole::Reader, 2);

    Worker superRow;
    superRow.id = 10000;
    superRow.employeeNo = QStringLiteral("ADMIN-001");
    superRow.name = QStringLiteral("系统管理员");
    superRow.username = QStringLiteral("admin");
    superRow.role = WorkerRole::Administrator;
    superRow.isSuperAdmin = true;
    store.workers.append(superRow);

    Reader profile;
    profile.id = 1;
    profile.name = QStringLiteral("读者");
    profile.username = QStringLiteral("reader");
    QCOMPARE(users.createReader(administrator, profile, QStringLiteral("secret")).code,
             ErrorCode::Forbidden);
    QVERIFY(users.createReader(librarian, profile, QStringLiteral("secret")).ok);
    QVERIFY(users.changeReaderPassword(reader, 1, QStringLiteral("newpass")).ok);
    QCOMPARE(users.changeReaderPassword(otherReader, 1, QStringLiteral("hacked")).code,
             ErrorCode::Forbidden);
    QCOMPARE(users.setReaderBlacklisted(reader, 1, true).code, ErrorCode::Forbidden);

    Worker staff;
    staff.id = 10002;
    staff.employeeNo = QStringLiteral("A-002");
    staff.name = QStringLiteral("管理员");
    staff.username = QStringLiteral("admin2");
    staff.role = WorkerRole::Administrator;
    QCOMPARE(users.createWorker(administrator, staff, QStringLiteral("secret")).code,
             ErrorCode::Forbidden);
    QVERIFY(users.createWorker(superAdmin, staff, QStringLiteral("secret")).ok);
    auto created = *users.findWorker(10002);
    QVERIFY(!created.isSuperAdmin);
    created.name = QStringLiteral("管理员二号");
    QCOMPARE(users.saveWorker(administrator, created).code, ErrorCode::Forbidden);
    QCOMPARE(users.saveWorker(superAdmin, created).ok, true);
    QCOMPARE(users.findWorker(10002)->name, QStringLiteral("管理员二号"));
    QCOMPARE(users.setWorkerEnabled(superAdmin, 10000, false).code, ErrorCode::Validation);
    QCOMPARE(users.createWorker(librarian, staff, QStringLiteral("secret")).code,
             ErrorCode::Forbidden);
}

void ApplicationQualityTest::readFailuresPropagateThroughQueryResults()
{
    FaultyStore store;
    AuthApplicationService auth(store);
    BookApplicationService books(store, store, auth);
    LoanApplicationService loans(store, store, store, store, auth);
    NoticeApplicationService notices(store, auth);
    StatisticsApplicationService statistics(store, auth);
    DashboardApplicationService dashboard(store);
    NotificationApplicationService notifications(store, store, store);
    AuditApplicationService audit(store, auth);
    const Session reader = makeSession(WorkerRole::Reader, 1);
    const Session librarian = makeSession(WorkerRole::Librarian, 10001);
    const Session administrator = makeSession(WorkerRole::Administrator, 10000);

    store.failBooks = true;
    const auto bookResult = books.searchBooks({}, PageRequest{});
    QVERIFY(!bookResult.ok);
    QCOMPARE(bookResult.code, ErrorCode::Unavailable);
    QVERIFY(!books.summary().ok);

    store.failLoans = true;
    const auto loanResult = loans.searchLoans(librarian, {});
    QVERIFY(!loanResult.ok);
    QCOMPARE(loanResult.code, ErrorCode::Unavailable);

    store.failNotices = true;
    const auto noticeResult = notices.all();
    QVERIFY(!noticeResult.ok);
    QCOMPARE(noticeResult.code, ErrorCode::Unavailable);
    const auto auditResult = audit.entries();
    QVERIFY(auditResult.ok); // 未注入失败时仍正常返回，避免把空结果与错误混淆。
    QVERIFY(auditResult.isEmpty());

    store.failStatisticsLoans = true;
    const auto statisticsResult = statistics.summary(administrator);
    QVERIFY(!statisticsResult.ok);
    QCOMPARE(statisticsResult.code, ErrorCode::Unavailable);
    DashboardSnapshot snapshot;
    const auto dashboardResult = dashboard.load(administrator, snapshot);
    QVERIFY(!dashboardResult.ok);
    QCOMPARE(dashboardResult.code, ErrorCode::Unavailable);

    NotificationSnapshot notificationsSnapshot;
    const auto notificationResult = notifications.load(reader, notificationsSnapshot);
    QVERIFY(!notificationResult.ok);
    QCOMPARE(notificationResult.code, ErrorCode::Unavailable);
}

void ApplicationQualityTest::paginationLoadsAllPagesAndDoesNotTruncateBooks()
{
    InMemoryStore store;
    AuthApplicationService auth(store);
    NoticeApplicationService notices(store, auth);
    BookApplicationService books(store, store, auth);

    for (int i = 0; i < 205; ++i) {
        NoticeRecord notice;
        notice.id = i + 1;
        notice.title = QStringLiteral("公告 %1").arg(i + 1);
        store.notices.append(notice);
        store.books.append(makeBook(1000 + i, QStringLiteral("图书 %1").arg(i + 1),
                                    QStringLiteral("CS"), 1, 1));
    }

    const auto allNotices = notices.all();
    QVERIFY(allNotices.ok);
    QCOMPARE(allNotices.size(), 205);
    QCOMPARE(allNotices.totalItems, 205);
    const auto secondPage = notices.page(PageRequest{2, 20});
    QVERIFY(secondPage.ok);
    QCOMPARE(secondPage.items.size(), 20);
    QCOMPARE(secondPage.totalPages(), 11);
    QCOMPARE(secondPage.items.first().id, 21);

    const auto allBooks = books.searchAllBooks();
    QVERIFY(allBooks.ok);
    QCOMPARE(allBooks.size(), 205);
    const auto bookPage = books.searchBooks({}, PageRequest{2, 100});
    QVERIFY(bookPage.ok);
    QCOMPARE(bookPage.totalItems, 205);
    QCOMPARE(bookPage.items.size(), 100);
    QCOMPARE(bookPage.totalPages(), 3);
}

void ApplicationQualityTest::loanQueriesAreScopedToReaderAndRejectWrongRoles()
{
    InMemoryStore store;
    store.books.append(makeBook(10, QStringLiteral("可借图书"), QStringLiteral("CS"), 2, 2));
    Reader first; first.id = 1; first.name = QStringLiteral("张三"); store.readers.append(first);
    Reader second; second.id = 2; second.name = QStringLiteral("李四"); store.readers.append(second);
    AuthApplicationService auth(store);
    LoanApplicationService loans(store, store, store, store, auth);

    const Session anonymous;
    const Session reader = makeSession(WorkerRole::Reader, 1);
    const Session librarian = makeSession(WorkerRole::Librarian, 10001);
    const Session administrator = makeSession(WorkerRole::Administrator, 10000);
    QCOMPARE(loans.borrowBook(anonymous, 1, 10).code, ErrorCode::Unauthenticated);
    QCOMPARE(loans.borrowBook(reader, 2, 10).code, ErrorCode::Forbidden);
    QCOMPARE(loans.borrowBook(administrator, 1, 10).code, ErrorCode::Forbidden);
    QVERIFY(loans.borrowBook(reader, 1, 10).ok);

    BorrowQuery query;
    query.readerId = 2; // 读者不能通过篡改查询参数查看他人记录。
    const auto rows = loans.searchLoans(reader, query);
    QVERIFY(rows.ok);
    QCOMPARE(rows.size(), 1);
    QCOMPARE(rows.items.first().loan.readerId, 1);
    QCOMPARE(loans.searchLoans(administrator, {}).code, ErrorCode::Forbidden);
    QVERIFY(loans.searchLoans(librarian, {}).ok);
}

void ApplicationQualityTest::dashboardSnapshotIsComputedInApplicationLayer()
{
    InMemoryStore store;
    const QDate today = QDate::currentDate();
    store.books.append(makeBook(1, QStringLiteral("A"), QStringLiteral("CS"), 3, 2));
    store.books.append(makeBook(2, QStringLiteral("B"), QStringLiteral("CS"), 1, 1));
    store.books.append(makeBook(3, QStringLiteral("C"), QStringLiteral("Art"), 2, 1));
    Book archived = makeBook(4, QStringLiteral("Old"), QStringLiteral("CS"), 9, 9);
    archived.archived = true;
    store.books.append(archived);
    store.loans.append({1, 1, today, today.addDays(10), {}, false, 0});
    store.loans.append({2, 1, today.addDays(-1), today.addDays(10), {}, false, 0});
    store.loans.append({2, 2, today.addDays(-2), today.addDays(10), {}, false, 0});
    store.readers.append({1, QStringLiteral("甲")});
    store.readers.append({2, QStringLiteral("乙")});

    DashboardApplicationService dashboard(store);
    DashboardSnapshot snapshot;
    QVERIFY(dashboard.load(makeSession(WorkerRole::Administrator, 10000), snapshot).ok);
    QCOMPARE(snapshot.totalCopies, 6);
    QCOMPARE(snapshot.availableCopies, 4);
    QCOMPARE(snapshot.todayLoans, 1);
    QCOMPARE(snapshot.registeredReaders, 2);
    QCOMPARE(snapshot.popularCategories.size(), 2);
    QCOMPARE(snapshot.popularCategories.first().first, QStringLiteral("CS"));
    QCOMPARE(snapshot.popularCategories.first().second, 2);
    QCOMPARE(snapshot.recommendedBooks.size(), 3);
    QCOMPARE(snapshot.recommendedBooks.first().id, 1);
    QCOMPARE(snapshot.recommendedBooks.at(1).id, 2);
}

void ApplicationQualityTest::notificationsApplyVisibilityAndDueDateRules()
{
    InMemoryStore store;
    const QDate today = QDate::currentDate();
    store.notices.append({1, QStringLiteral("已发布一"), QStringLiteral("正文"), true, {}});
    store.notices.append({2, QStringLiteral("未发布"), QStringLiteral("正文"), false, {}});
    store.notices.append({3, QStringLiteral("已发布二"), QStringLiteral("正文"), true, {}});
    store.books.append(makeBook(10, QStringLiteral("逾期书"), QStringLiteral("CS"), 1, 0));
    store.books.append(makeBook(11, QStringLiteral("临期书"), QStringLiteral("CS"), 1, 0));
    store.books.append(makeBook(12, QStringLiteral("他人逾期"), QStringLiteral("CS"), 1, 0));
    store.loans.append({1, 10, today.addDays(-20), today.addDays(-2), {}, false, 0});
    store.loans.append({1, 11, today.addDays(-20), today.addDays(3), {}, false, 0});
    store.loans.append({2, 12, today.addDays(-20), today.addDays(-1), {}, false, 0});
    store.loans.append({1, 12, today.addDays(-20), today.addDays(-5), today, true, 0});

    NotificationApplicationService notifications(store, store, store);
    NotificationSnapshot readerSnapshot;
    QVERIFY(notifications.load(makeSession(WorkerRole::Reader, 1), readerSnapshot).ok);
    QCOMPARE(readerSnapshot.publishedNotices.size(), 2);
    QCOMPARE(readerSnapshot.overdueLoans.size(), 1);
    QCOMPARE(readerSnapshot.overdueLoans.first().overdueDays, 2);
    QVERIFY(readerSnapshot.overdueLoans.first().bookLabel.contains(QStringLiteral("逾期书")));
    QCOMPARE(readerSnapshot.dueSoonLoans.size(), 1);
    QCOMPARE(readerSnapshot.totalCount(), 4);

    NotificationSnapshot librarianSnapshot;
    QVERIFY(notifications.load(makeSession(WorkerRole::Librarian, 10001), librarianSnapshot).ok);
    QCOMPARE(librarianSnapshot.publishedNotices.size(), 2);
    QCOMPARE(librarianSnapshot.overdueLoans.size(), 2);
    QCOMPARE(librarianSnapshot.dueSoonLoans.size(), 1);
    QCOMPARE(librarianSnapshot.totalCount(), 5);

    NotificationSnapshot adminSnapshot;
    QVERIFY(notifications.load(makeSession(WorkerRole::Administrator, 10000), adminSnapshot).ok);
    QCOMPARE(adminSnapshot.publishedNotices.size(), 2);
    QVERIFY(adminSnapshot.overdueLoans.isEmpty());
    QVERIFY(adminSnapshot.dueSoonLoans.isEmpty());
    QCOMPARE(adminSnapshot.totalCount(), 2);
}

void ApplicationQualityTest::dueReminderPublishingIsRestrictedToLibrarian()
{
    InMemoryStore store;
    AuthApplicationService auth(store);
    NoticeApplicationService notices(store, auth);
    NotificationApplicationService notifications(store, store, store);
    const Session librarian = makeSession(WorkerRole::Librarian, 10001);

    const QDate today = QDate::currentDate();
    store.books.append(makeBook(10, QStringLiteral("逾期书"), QStringLiteral("CS"), 1, 0));
    store.books.append(makeBook(11, QStringLiteral("临期书"), QStringLiteral("CS"), 1, 0));
    store.loans.append({1, 10, today.addDays(-20), today.addDays(-2), {}, false, 0});
    store.loans.append({1, 11, today.addDays(-20), today.addDays(3), {}, false, 0});

    NotificationSnapshot snapshot;
    QVERIFY(notifications.load(librarian, snapshot).ok);
    QCOMPARE(snapshot.overdueLoans.size(), 1);
    QCOMPARE(snapshot.dueSoonLoans.size(), 1);

    // 只有馆员可发送；读者与管理员均被拒绝且不落库。
    int count = -1;
    QCOMPARE(notices.sendDueReminder(makeSession(WorkerRole::Reader, 1),
                                     snapshot.dueSoonLoans, snapshot.overdueLoans,
                                     count).code, ErrorCode::Forbidden);
    QCOMPARE(count, 0);
    QCOMPARE(notices.sendDueReminder(makeSession(WorkerRole::Administrator, 10000),
                                     snapshot.dueSoonLoans, snapshot.overdueLoans,
                                     count).code, ErrorCode::Forbidden);
    QVERIFY(store.notices.isEmpty());

    const auto empty = notices.sendDueReminder(librarian, {}, {}, count);
    QVERIFY(empty.ok);
    QCOMPARE(count, 0);
    QVERIFY(store.notices.isEmpty()); // 无到期借阅时不发空公告

    const auto sent = notices.sendDueReminder(librarian, snapshot.dueSoonLoans,
                                              snapshot.overdueLoans, count);
    QVERIFY2(sent.ok, qPrintable(sent.message));
    QCOMPARE(count, 2);
    QCOMPARE(store.notices.size(), 1);
    QVERIFY(store.notices.first().published);
    QVERIFY(store.notices.first().title.contains(QStringLiteral("到期提醒")));
    QVERIFY(store.notices.first().content.contains(QStringLiteral("逾期书")));
    QVERIFY(store.notices.first().content.contains(QStringLiteral("临期书")));
    QVERIFY(notifications.load(librarian, snapshot).ok);
    QCOMPARE(snapshot.publishedNotices.size(), 1); // 读者通知中心能看到新提醒
}

void ApplicationQualityTest::blacklistEnforcedByApplicationLayerAndSynchronized()
{
    InMemoryStore store;
    AuthApplicationService auth(store);
    UserApplicationService users(store, store, auth);
    LoanApplicationService loans(store, store, store, store, auth);

    Reader reader;
    reader.id = 1;
    reader.name = QStringLiteral("张三");
    reader.username = QStringLiteral("zhangsan");
    store.readers.append(reader);
    store.books.append(makeBook(10, QStringLiteral("三体"), QStringLiteral("科幻"), 1, 1));
    const Session librarian = makeSession(WorkerRole::Librarian, 10001);
    const Session readerSession = makeSession(WorkerRole::Reader, 1);

    QVERIFY(loans.borrowBook(readerSession, 1, 10).ok);
    QVERIFY(loans.returnBook(readerSession, 1, 10).ok);
    QVERIFY(users.blacklistedReaders().items.isEmpty());

    QVERIFY(users.setReaderBlacklisted(librarian, 1, true).ok);
    QCOMPARE(users.blacklistedReaders().items.size(), 1);
    QCOMPARE(users.blacklistedReaders().items.first().id, 1);
    QCOMPARE(loans.borrowBook(readerSession, 1, 10).code, ErrorCode::Forbidden);
    QCOMPARE(loans.borrowBook(librarian, 1, 10).code, ErrorCode::Forbidden);
    QCOMPARE(loans.reserveBook(librarian, 1, 10).code, ErrorCode::Forbidden);
    QCOMPARE(loans.renewBook(librarian, 1, 10).code, ErrorCode::Forbidden);
    QCOMPARE(store.loans.size(), 1); // 只有之前已归还的记录，黑名单期间没有新借阅
    QCOMPARE(store.books.first().available, 1);

    QVERIFY(users.setReaderBlacklisted(librarian, 1, false).ok);
    QVERIFY(users.blacklistedReaders().items.isEmpty());
    QVERIFY(loans.borrowBook(librarian, 1, 10).ok);
}

QTEST_GUILESS_MAIN(ApplicationQualityTest)
#include "application_quality_test.moc"
