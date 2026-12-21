#include "infrastructure/mysql/DatabaseRevisionWatcher.h"

#include "infrastructure/mysql/DataRevisionReader.h"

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
    if (!database.isOpen() && !database.open()) {
        reportError(database.lastError());
        return;
    }
    DataRevisions revisions;
    QString error;
    if (!readDataRevisions(database, revisions, error)) {
        reportError(error);
        database.close();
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
    if (lastError == message) return;
    lastError = message;
    emit errorOccurred(lastError);
}
