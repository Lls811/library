#ifndef LIBRARY_COMMON_DATAREVISIONS_H
#define LIBRARY_COMMON_DATAREVISIONS_H

#include <QtGlobal>

struct DataRevisions
{
    qint64 core = 0;
    qint64 settings = 0;
    qint64 notices = 0;
    qint64 audit = 0;
};

#endif // LIBRARY_COMMON_DATAREVISIONS_H
