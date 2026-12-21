#ifndef LIBRARY_INFRASTRUCTURE_MYSQLLOANREPOSITORY_H
#define LIBRARY_INFRASTRUCTURE_MYSQLLOANREPOSITORY_H

#include "application/ports/Repositories.h"
#include "infrastructure/repositories/MySqlRepositoryBase.h"

namespace Library::Infrastructure {

class MySqlLoanRepository final : public Application::ILoanRepository,
                                  protected MySqlRepositoryBase
{
public:
    explicit MySqlLoanRepository(MySqlConnection &connection);
    OperationResult list(int readerId, const PageRequest &page,
                         PageResult<Loan> &result) const override;
    OperationResult borrow(int readerId, int bookId, const QDate &date,
                           int loanDays, Loan &created) override;
    OperationResult returnBook(int readerId, int bookId, const QDate &date,
                               Loan &returned, int &promotedReservations) override;
    OperationResult renew(int readerId, int bookId, const QDate &date,
                          int loanDays, int maxRenewals, Loan &renewed) override;
};

class MySqlReservationRepository final : public Application::IReservationRepository,
                                         protected MySqlRepositoryBase
{
public:
    explicit MySqlReservationRepository(MySqlConnection &connection);
    OperationResult list(int readerId, const PageRequest &page,
                         PageResult<Reservation> &result) const override;
    OperationResult findById(int id, Reservation &reservation, bool &found) const override;
    OperationResult reserve(int readerId, int bookId, const QDate &date,
                            Reservation &created) override;
    OperationResult cancel(int reservationId, const QDate &date,
                           int &promotedReservations) override;
};

} // namespace Library::Infrastructure

#endif // LIBRARY_INFRASTRUCTURE_MYSQLLOANREPOSITORY_H
