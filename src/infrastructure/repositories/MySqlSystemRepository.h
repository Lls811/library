#ifndef LIBRARY_INFRASTRUCTURE_MYSQLSYSTEMREPOSITORY_H
#define LIBRARY_INFRASTRUCTURE_MYSQLSYSTEMREPOSITORY_H

#include "application/ports/Repositories.h"
#include "infrastructure/repositories/MySqlRepositoryBase.h"

namespace Library::Infrastructure {

class MySqlSettingsRepository final : public Application::ISettingsRepository,
                                      protected MySqlRepositoryBase
{
public:
    explicit MySqlSettingsRepository(MySqlConnection &connection);
    OperationResult load(SystemInformation &information, bool &found) const override;
    OperationResult save(const SystemInformation &information) override;
};

class MySqlNoticeRepository final : public Application::INoticeRepository,
                                    protected MySqlRepositoryBase
{
public:
    explicit MySqlNoticeRepository(MySqlConnection &connection);
    OperationResult list(const PageRequest &page,
                         PageResult<NoticeRecord> &result) const override;
    OperationResult insert(NoticeRecord &notice) override;
    OperationResult update(const NoticeRecord &notice) override;
    OperationResult remove(int id) override;
    OperationResult setPublished(int id, bool published) override;
};

class MySqlAuditRepository final : public Application::IAuditRepository,
                                   protected MySqlRepositoryBase
{
public:
    explicit MySqlAuditRepository(MySqlConnection &connection);
    OperationResult list(const PageRequest &page,
                         PageResult<AuditRecord> &result) const override;
    OperationResult append(const AuditRecord &record, qint64 &id) override;
    OperationResult clear() override;
};

class MySqlStatisticsRepository final : public Application::IStatisticsRepository,
                                        protected MySqlRepositoryBase
{
public:
    explicit MySqlStatisticsRepository(MySqlConnection &connection);
    OperationResult loadBooks(QList<Book> &books) const override;
    OperationResult loadRecommendedCovers(QList<Book> &books) const override;
    OperationResult loadLoans(QList<Loan> &loans) const override;
    OperationResult loadReaders(QList<Reader> &readers) const override;
    OperationResult loadWorkers(QList<Worker> &workers) const override;
};

} // namespace Library::Infrastructure

#endif // LIBRARY_INFRASTRUCTURE_MYSQLSYSTEMREPOSITORY_H
