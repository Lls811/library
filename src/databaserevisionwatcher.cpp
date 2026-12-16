#include "include/database/databaserevisionwatcher.h"

#include "include/database/librarydatabase.h"

#include <QTimer>

void DatabaseRevisionWatcher::start()
{
    timer = new QTimer(this);
    timer->setInterval(2000);
    connect(timer, &QTimer::timeout, this, &DatabaseRevisionWatcher::poll);
    timer->start();
    poll();
}

void DatabaseRevisionWatcher::poll()
{
    if (!database) {
        database = std::make_unique<LibraryDatabase>();
        if (!database->open()) {
            reportError(database->lastError());
            database.reset();
            return;
        }
    }

    DataRevisions revisions;
    if (!database->loadDataRevisions(revisions)) {
        reportError(database->lastError());
        database.reset();
        return;
    }

    if (!lastError.isEmpty()) {
        lastError.clear();
        emit recovered();
    }
    emit revisionsChanged(revisions.core, revisions.settings,
                          revisions.notices, revisions.audit);
}

void DatabaseRevisionWatcher::reportError(const QString &message)
{
    if (lastError == message) {
        return;
    }
    lastError = message;
    emit errorOccurred(lastError);
}
