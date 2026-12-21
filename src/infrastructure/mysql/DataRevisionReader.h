#ifndef LIBRARY_INFRASTRUCTURE_MYSQL_DATAREVISIONREADER_H
#define LIBRARY_INFRASTRUCTURE_MYSQL_DATAREVISIONREADER_H

#include "common/DataRevisions.h"

class MySqlConnection;
class QString;

bool readDataRevisions(MySqlConnection &connection, DataRevisions &revisions,
                       QString &errorMessage);

#endif // LIBRARY_INFRASTRUCTURE_MYSQL_DATAREVISIONREADER_H
