#include <QtTest>

#include "application/ports/Repositories.h"

#include <limits>

class ApplicationContractsTest : public QObject
{
    Q_OBJECT

private slots:
    void pageRequestValidatesBoundsAndCalculatesSafeOffset()
    {
        Library::PageRequest request;
        QVERIFY(request.isValid());
        QCOMPARE(request.offset(), qint64(0));

        request.page = 3;
        request.pageSize = 25;
        QCOMPARE(request.offset(), qint64(50));

        request.pageSize = Library::PageRequest::MaximumPageSize + 1;
        QVERIFY(!request.isValid());
        request.pageSize = Library::PageRequest::DefaultPageSize;
        request.page = std::numeric_limits<int>::max();
        QVERIFY(request.isValid());
        QVERIFY(request.offset() > std::numeric_limits<int>::max());
    }

    void pageResultCalculatesEmptyAndPartialPages()
    {
        Library::PageResult<int> result;
        QCOMPARE(result.totalPages(), 0);

        result.totalItems = 41;
        result.request.pageSize = 20;
        QCOMPARE(result.totalPages(), 3);
    }

    void operationResultsCarryStableErrorCodes()
    {
        const auto success = Library::OperationResult::success();
        QVERIFY(success.ok);
        QCOMPARE(success.code, Library::ErrorCode::None);

        const auto failure = Library::OperationResult::failure(
            QStringLiteral("conflict"), Library::ErrorCode::Conflict);
        QVERIFY(!failure.ok);
        QCOMPARE(failure.code, Library::ErrorCode::Conflict);
    }
};

QTEST_APPLESS_MAIN(ApplicationContractsTest)
#include "application_contracts_test.moc"
