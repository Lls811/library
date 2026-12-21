#ifndef LIBRARY_APPLICATION_DTO_AUDITRECORD_H
#define LIBRARY_APPLICATION_DTO_AUDITRECORD_H

#include <QDateTime>
#include <QString>

namespace Library {

struct AuditRecord {
    QDateTime time;
    QString operatorName;
    QString action;
    QString detail;
};

} // namespace Library

#endif // LIBRARY_APPLICATION_DTO_AUDITRECORD_H
