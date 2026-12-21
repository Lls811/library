#ifndef LIBRARY_TESTS_INMEMORYSTORE_H
#define LIBRARY_TESTS_INMEMORYSTORE_H

#include "application/ports/Repositories.h"

#include <algorithm>

using namespace Library;
using namespace Library::Application;

// Deterministic in-memory repository suite used only by unit and widget tests.
class InMemoryStore : public IBookRepository, public IKindRepository,
                            public ILoanRepository, public IReservationRepository,
                            public IReaderRepository, public IUserRepository,
                            public IAuthenticationRepository, public ISettingsRepository,
                            public INoticeRepository, public IAuditRepository,
                            public IStatisticsRepository
{
public:
    QList<Book> books;
    QList<Kind> kinds;
    QList<Loan> loans;
    QList<Reservation> reservations;
    QList<Reader> readers;
    QList<Worker> workers;
    SystemInformation settings;
    bool settingsFound = true;
    QList<NoticeRecord> notices;
    QList<AuditRecord> audits;

    static QList<Book> &emptyBooks() { static QList<Book> value; return value; }

    OperationResult list(QList<Book> &out) const override { out = books; return ok(); }
    OperationResult findById(int id, Book &book, bool &found) const override
    {
        found = false;
        for (const auto &item : books) if (item.id == id) { book = item; found = true; break; }
        return ok();
    }
    OperationResult save(const Book &book, bool isNew, const Book * = nullptr) override
    {
        for (auto &item : books) if (item.id == book.id) { item = book; return ok(); }
        if (!isNew) return failure(QStringLiteral("记录不存在。"), ErrorCode::NotFound);
        books.append(book);
        return ok();
    }
    OperationResult remove(const Book &expected) override
    {
        const auto it = std::find_if(books.begin(), books.end(), [&](const Book &b) { return b.id == expected.id; });
        if (it == books.end()) return failure(QStringLiteral("图书不存在。"), ErrorCode::NotFound);
        if (std::any_of(loans.cbegin(), loans.cend(), [&](const Loan &l) { return l.bookId == expected.id; })
            || std::any_of(reservations.cbegin(), reservations.cend(), [&](const Reservation &r) { return r.bookId == expected.id; })) {
            return failure(QStringLiteral("该图书存在借阅或预约历史，不能删除。"), ErrorCode::Conflict);
        }
        books.erase(it);
        return ok();
    }
    OperationResult setArchived(int id, bool archived) override
    {
        for (auto &book : books) if (book.id == id) {
            if (archived && std::any_of(loans.cbegin(), loans.cend(), [id](const Loan &l) { return l.bookId == id && !l.returned; })) {
                return failure(QStringLiteral("该图书仍有未归还的借阅记录。"), ErrorCode::Conflict);
            }
            book.archived = archived;
            return ok();
        }
        return failure(QStringLiteral("图书不存在。"), ErrorCode::NotFound);
    }

    OperationResult list(QList<Kind> &out) const override { out = kinds; return ok(); }
    OperationResult findById(int id, Kind &kind, bool &found) const override
    {
        found = false;
        for (const auto &item : kinds) if (item.id == id) { kind = item; found = true; break; }
        return ok();
    }
    OperationResult findByName(const QString &name, Kind &kind, bool &found) const override
    {
        found = false;
        for (const auto &item : kinds) if (item.name.compare(name.trimmed(), Qt::CaseInsensitive) == 0) {
            kind = item; found = true; break;
        }
        return ok();
    }
    OperationResult save(const Kind &kind, const QString &oldName, const Kind * = nullptr) override
    {
        bool existing = false;
        for (auto &item : kinds) if (item.id == kind.id) { item = kind; existing = true; break; }
        if (!existing) kinds.append(kind);
        if (!oldName.isEmpty() && oldName != kind.name) {
            for (auto &book : books) if (book.category.compare(oldName, Qt::CaseInsensitive) == 0) book.category = kind.name;
        }
        return ok();
    }
    OperationResult setEnabled(int id, bool enabled) override
    {
        for (auto &kind : kinds) if (kind.id == id) { kind.enabled = enabled; return ok(); }
        for (auto &reader : readers) if (reader.id == id) { reader.enabled = enabled; return ok(); }
        return failure(QStringLiteral("记录不存在。"), ErrorCode::NotFound);
    }
    OperationResult remove(const Kind &expected) override
    {
        const auto it = std::find_if(kinds.begin(), kinds.end(), [&](const Kind &k) { return k.id == expected.id; });
        if (it == kinds.end()) return failure(QStringLiteral("分类不存在。"), ErrorCode::NotFound);
        if (std::any_of(books.cbegin(), books.cend(), [&](const Book &b) { return b.category.compare(expected.name, Qt::CaseInsensitive) == 0; })) {
            return failure(QStringLiteral("该分类仍被图书使用。"), ErrorCode::Conflict);
        }
        kinds.erase(it);
        return ok();
    }
    OperationResult bookCount(const QString &kindName, bool includeArchived, int &count) const override
    {
        count = 0;
        for (const auto &book : books) if ((includeArchived || !book.archived) && book.category.compare(kindName.trimmed(), Qt::CaseInsensitive) == 0) ++count;
        return ok();
    }

    template <typename T>
    static OperationResult pageOf(const QList<T> &all, const PageRequest &page, PageResult<T> &result)
    {
        if (!page.isValid()) return failure(QStringLiteral("分页参数无效。"), ErrorCode::Validation);
        result = {};
        result.request = page;
        result.totalItems = all.size();
        for (int i = int(page.offset()); i < all.size() && i < page.offset() + page.pageSize; ++i) result.items.append(all.at(i));
        return ok();
    }

    OperationResult list(int readerId, const PageRequest &page, PageResult<Loan> &result) const override
    {
        QList<Loan> filtered;
        for (const auto &loan : loans) if (readerId <= 0 || loan.readerId == readerId) filtered.append(loan);
        return pageOf(filtered, page, result);
    }
    OperationResult borrow(int readerId, int bookId, const QDate &date, int loanDays, Loan &created) override
    {
        auto reader = findReaderValue(readerId);
        if (!reader) return failure(QStringLiteral("读者不存在。"), ErrorCode::NotFound);
        if (!reader->enabled) return failure(QStringLiteral("读者账号已停用。"), ErrorCode::Validation);
        if (reader->blacklisted) return failure(QStringLiteral("读者已被列入黑名单。"), ErrorCode::Validation);
        auto *book = findBookPtr(bookId);
        if (!book) return failure(QStringLiteral("图书不存在。"), ErrorCode::NotFound);
        if (book->archived) return failure(QStringLiteral("图书已下架。"), ErrorCode::Validation);
        if (book->available <= 0) return failure(QStringLiteral("图书当前没有可借库存。"), ErrorCode::Conflict);
        auto ready = std::find_if(reservations.begin(), reservations.end(), [&](const Reservation &r) { return r.bookId == bookId && r.state == ReservationState::Ready; });
        if (ready != reservations.end() && ready->readerId != readerId) return failure(QStringLiteral("该图书已为其他读者保留。"), ErrorCode::Conflict);
        if (std::any_of(loans.cbegin(), loans.cend(), [&](const Loan &l) { return l.readerId == readerId && l.bookId == bookId && !l.returned; })) {
            return failure(QStringLiteral("该读者已借阅此图书。"), ErrorCode::Conflict);
        }
        const QDate due = date.addDays(qBound(1, loanDays, 365));
        created = {readerId, bookId, date, due, {}, false, 0};
        loans.append(created);
        --book->available;
        for (auto &reservation : reservations) if (reservation.readerId == readerId && reservation.bookId == bookId
            && (reservation.state == ReservationState::Waiting || reservation.state == ReservationState::Ready)) {
            reservation.state = ReservationState::Fulfilled; reservation.readyDate = {};
        }
        return ok();
    }
    int promote(int bookId, const QDate &date)
    {
        auto *book = findBookPtr(bookId);
        if (!book) return 0;
        int ready = 0;
        for (const auto &r : reservations) if (r.bookId == bookId && r.state == ReservationState::Ready) ++ready;
        int promoted = 0;
        while (ready < book->available) {
            Reservation *next = nullptr;
            for (auto &r : reservations) if (r.bookId == bookId && r.state == ReservationState::Waiting
                && (!next || r.createdDate < next->createdDate || (r.createdDate == next->createdDate && r.id < next->id))) next = &r;
            if (!next) break;
            next->state = ReservationState::Ready; next->readyDate = date;
            ++ready; ++promoted;
        }
        return promoted;
    }
    OperationResult returnBook(int readerId, int bookId, const QDate &date, Loan &returned, int &promoted) override
    {
        auto *book = findBookPtr(bookId);
        if (!book) return failure(QStringLiteral("图书不存在。"), ErrorCode::NotFound);
        auto loan = std::find_if(loans.begin(), loans.end(), [&](const Loan &l) { return l.readerId == readerId && l.bookId == bookId && !l.returned; });
        if (loan == loans.end()) return failure(QStringLiteral("未找到未归还的借阅记录。"), ErrorCode::NotFound);
        loan->returned = true; loan->returnDate = date; returned = *loan;
        book->available = qMin(book->total, book->available + 1);
        promoted = promote(bookId, date);
        return ok();
    }
    OperationResult renew(int readerId, int bookId, const QDate &today, int loanDays, int maxRenewals, Loan &renewed) override
    {
        auto loan = std::find_if(loans.begin(), loans.end(), [&](const Loan &l) { return l.readerId == readerId && l.bookId == bookId && !l.returned; });
        if (loan == loans.end()) return failure(QStringLiteral("未找到未归还的借阅记录。"), ErrorCode::NotFound);
        if (loan->dueDate < today) return failure(QStringLiteral("逾期借阅不能续借。"), ErrorCode::Validation);
        if (loan->renewCount >= maxRenewals) return failure(QStringLiteral("已达到最大续借次数 %1 次。").arg(maxRenewals), ErrorCode::Conflict);
        if (std::any_of(reservations.cbegin(), reservations.cend(), [&](const Reservation &r) { return r.bookId == bookId && r.readerId != readerId && (r.state == ReservationState::Waiting || r.state == ReservationState::Ready); })) {
            return failure(QStringLiteral("有其他读者预约，不能续借。"), ErrorCode::Conflict);
        }
        loan->dueDate = loan->dueDate.addDays(qBound(1, loanDays, 365)); ++loan->renewCount; renewed = *loan;
        return ok();
    }

    OperationResult list(int readerId, const PageRequest &page, PageResult<Reservation> &result) const override
    {
        QList<Reservation> filtered;
        for (const auto &r : reservations) if (readerId <= 0 || r.readerId == readerId) filtered.append(r);
        std::sort(filtered.begin(), filtered.end(), [](const Reservation &a, const Reservation &b) { return a.id < b.id; });
        return pageOf(filtered, page, result);
    }
    OperationResult findById(int id, Reservation &reservation, bool &found) const override
    {
        found = false;
        for (const auto &r : reservations) if (r.id == id) { reservation = r; found = true; break; }
        return ok();
    }
    OperationResult reserve(int readerId, int bookId, const QDate &date, Reservation &created) override
    {
        auto reader = findReaderValue(readerId);
        if (!reader) return failure(QStringLiteral("读者不存在。"), ErrorCode::NotFound);
        if (!reader->enabled || reader->blacklisted) return failure(QStringLiteral("读者账号已停用或已被列入黑名单。"), ErrorCode::Validation);
        auto *book = findBookPtr(bookId);
        if (!book) return failure(QStringLiteral("图书不存在。"), ErrorCode::NotFound);
        if (book->archived) return failure(QStringLiteral("图书已下架。"), ErrorCode::Validation);
        if (book->available > 0) return failure(QStringLiteral("图书有可借库存时无需预约。"), ErrorCode::Validation);
        if (std::any_of(loans.cbegin(), loans.cend(), [&](const Loan &l) { return l.readerId == readerId && l.bookId == bookId && !l.returned; }))
            return failure(QStringLiteral("该读者已借阅此图书。"), ErrorCode::Conflict);
        if (std::any_of(reservations.cbegin(), reservations.cend(), [&](const Reservation &r) { return r.readerId == readerId && r.bookId == bookId && (r.state == ReservationState::Waiting || r.state == ReservationState::Ready); }))
            return failure(QStringLiteral("已有进行中的预约记录。"), ErrorCode::Conflict);
        int next = 1; for (const auto &r : reservations) next = qMax(next, r.id + 1);
        created = {next, readerId, bookId, date, ReservationState::Waiting, {}};
        reservations.append(created);
        return ok();
    }
    OperationResult cancel(int id, const QDate &date, int &promoted) override
    {
        promoted = 0;
        auto target = std::find_if(reservations.begin(), reservations.end(), [&](const Reservation &r) { return r.id == id; });
        if (target == reservations.end()) return failure(QStringLiteral("预约记录不存在。"), ErrorCode::NotFound);
        if (target->state != ReservationState::Waiting && target->state != ReservationState::Ready) return failure(QStringLiteral("该预约当前不可取消。"), ErrorCode::Conflict);
        const bool wasReady = target->state == ReservationState::Ready;
        target->state = ReservationState::Cancelled; target->readyDate = {};
        if (wasReady) promoted = promote(target->bookId, date);
        return ok();
    }

    OperationResult findById(int id, Reader &reader, bool &found) const override
    {
        found = false;
        for (const auto &item : readers) if (item.id == id) { reader = item; found = true; break; }
        return ok();
    }
    static bool matches(const QString &keyword, const QStringList &fields)
    {
        return keyword.trimmed().isEmpty() || fields.join(' ').contains(keyword.trimmed(), Qt::CaseInsensitive);
    }
    OperationResult search(const QString &keyword, const PageRequest &page, PageResult<Reader> &result) const override
    {
        QList<Reader> filtered;
        for (const auto &r : readers) if (matches(keyword, {QString::number(r.id), r.name, r.type, r.phone, r.username})) filtered.append(r);
        return pageOf(filtered, page, result);
    }
    OperationResult save(const Reader &reader, bool isNew, const Reader * = nullptr) override
    {
        for (auto &item : readers) if (item.id == reader.id) { item = reader; return ok(); }
        if (!isNew) return failure(QStringLiteral("读者不存在。"), ErrorCode::NotFound);
        readers.append(reader); return ok();
    }
    OperationResult setBlacklisted(int id, bool blacklisted) override
    {
        for (auto &r : readers) if (r.id == id) { r.blacklisted = blacklisted; return ok(); }
        return failure(QStringLiteral("读者不存在。"), ErrorCode::NotFound);
    }
    OperationResult recordLogin(int id, const QDateTime &dateTime) override
    {
        for (auto &r : readers) if (r.id == id) { r.lastLogin = dateTime; return ok(); }
        return failure(QStringLiteral("读者不存在。"), ErrorCode::NotFound);
    }
    OperationResult findWorkerById(int id, Worker &worker, bool &found) const override
    {
        found = false;
        for (const auto &item : workers) if (item.id == id) { worker = item; found = true; break; }
        return ok();
    }
    OperationResult searchWorkers(const QString &keyword, const PageRequest &page, PageResult<Worker> &result) const override
    {
        QList<Worker> filtered;
        for (const auto &w : workers) if (matches(keyword, {QString::number(w.id), w.employeeNo, w.name, w.phone, w.username})) filtered.append(w);
        return pageOf(filtered, page, result);
    }
    OperationResult usernameExists(const QString &username, int exceptId, bool &exists) const override
    {
        exists = false;
        for (const auto &r : readers) if (r.id != exceptId && r.username.compare(username, Qt::CaseInsensitive) == 0) { exists = true; break; }
        for (const auto &w : workers) if (w.id != exceptId && w.username.compare(username, Qt::CaseInsensitive) == 0) { exists = true; break; }
        return ok();
    }
    OperationResult saveWorker(const Worker &worker, bool isNew, const Worker * = nullptr) override
    {
        for (auto &item : workers) if (item.id == worker.id) { item = worker; return ok(); }
        if (!isNew) return failure(QStringLiteral("馆员不存在。"), ErrorCode::NotFound);
        workers.append(worker); return ok();
    }
    OperationResult setWorkerEnabled(int id, bool enabled) override
    {
        for (auto &w : workers) if (w.id == id) { w.enabled = enabled; return ok(); }
        return failure(QStringLiteral("馆员不存在。"), ErrorCode::NotFound);
    }
    OperationResult recordWorkerLogin(int id, const QDate &date) override
    {
        for (auto &w : workers) if (w.id == id) { w.lastLoginDate = date; return ok(); }
        return failure(QStringLiteral("馆员不存在。"), ErrorCode::NotFound);
    }

    OperationResult findAccount(const QString &username, AuthenticationAccount &account) const override
    {
        for (const auto &r : readers) if (r.username.compare(username, Qt::CaseInsensitive) == 0) {
            account.workerAccount = false; account.reader = r; return ok();
        }
        for (const auto &w : workers) if (w.username.compare(username, Qt::CaseInsensitive) == 0) {
            account.workerAccount = true; account.worker = w; return ok();
        }
        return failure(QStringLiteral("馆员不存在。"), ErrorCode::NotFound);
    }
    OperationResult recordLogin(int id, bool workerAccount, const QDateTime &dateTime) override
    {
        if (workerAccount) return recordWorkerLogin(id, dateTime.date());
        return this->recordLogin(id, dateTime);
    }

    OperationResult load(SystemInformation &info, bool &found) const override
    {
        found = settingsFound; if (found) info = settings; return ok();
    }
    OperationResult save(const SystemInformation &info) override { settings = info; settingsFound = true; return ok(); }

    OperationResult list(const PageRequest &page, PageResult<NoticeRecord> &result) const override
    {
        return pageOf(notices, page, result);
    }
    OperationResult insert(NoticeRecord &notice) override
    {
        if (notice.id <= 0) { notice.id = 1; for (const auto &n : notices) notice.id = qMax(notice.id, n.id + 1); }
        notices.prepend(notice); return ok();
    }
    OperationResult update(const NoticeRecord &notice) override
    {
        for (auto &n : notices) if (n.id == notice.id) { n.title = notice.title; n.content = notice.content; return ok(); }
        return failure(QStringLiteral("公告不存在。"), ErrorCode::NotFound);
    }
    OperationResult remove(int id) override
    {
        for (int i = 0; i < notices.size(); ++i) if (notices.at(i).id == id) { notices.removeAt(i); return ok(); }
        return failure(QStringLiteral("公告不存在。"), ErrorCode::NotFound);
    }
    OperationResult setPublished(int id, bool published) override
    {
        for (auto &n : notices) if (n.id == id) { n.published = published; return ok(); }
        return failure(QStringLiteral("公告不存在。"), ErrorCode::NotFound);
    }

    OperationResult list(const PageRequest &page, PageResult<AuditRecord> &result) const override
    {
        return pageOf(audits, page, result);
    }
    OperationResult append(const AuditRecord &record, qint64 &id) override
    {
        audits.prepend(record); id = audits.size();
        while (audits.size() > 500) audits.removeLast();
        return ok();
    }
    OperationResult clear() override { audits.clear(); return ok(); }

    OperationResult loadBooks(QList<Book> &out) const override { out = books; return ok(); }
    OperationResult loadLoans(QList<Loan> &out) const override { out = loans; return ok(); }
    OperationResult loadReaders(QList<Reader> &out) const override { out = readers; return ok(); }
    OperationResult loadWorkers(QList<Worker> &out) const override { out = workers; return ok(); }

private:
    static OperationResult ok() { return OperationResult::success(); }
    static OperationResult failure(const QString &message, ErrorCode code) { return OperationResult::failure(message, code); }
    Book *findBookPtr(int id) { for (auto &b : books) if (b.id == id) return &b; return nullptr; }
    std::optional<Reader> findReaderValue(int id) const
    {
        for (const auto &r : readers) if (r.id == id) return r;
        return std::nullopt;
    }
};

#endif // LIBRARY_TESTS_INMEMORYSTORE_H
