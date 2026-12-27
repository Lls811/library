#include "application/contracts/PresentationTypes.h"

namespace Library::Application {

QString LoanView::statusText() const
{
    if (loan.returned) return QStringLiteral("已归还");
    if (overdue) return QStringLiteral("已逾期 %1 天").arg(overdueDays);
    return QStringLiteral("借阅中");
}

QString LoanView::fineText() const
{
    if (fineCents <= 0) return QStringLiteral("—");
    return QStringLiteral("%1 元").arg(QString::number(fineCents / 100.0, 'f', 2));
}

} // namespace Library::Application
