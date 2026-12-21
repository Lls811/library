#ifndef LIBRARY_APPLICATION_DTO_NOTICERECORD_H
#define LIBRARY_APPLICATION_DTO_NOTICERECORD_H

#include <QDateTime>
#include <QString>

namespace Library {

struct NoticeRecord {
    int id = 0;
    QString title;
    QString content;
    bool published = true;
    QDateTime createdAt;
};

} // namespace Library

#endif // LIBRARY_APPLICATION_DTO_NOTICERECORD_H
