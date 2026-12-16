#ifndef LIBRARY_DATABASE_DATABASEREVISIONWATCHER_H
#define LIBRARY_DATABASE_DATABASEREVISIONWATCHER_H

#include <QObject>
#include <QString>
#include <memory>

class QTimer;
class LibraryDatabase;

class DatabaseRevisionWatcher : public QObject
{
    Q_OBJECT

public slots:
    void start();

signals:
    void revisionsChanged(qint64 core, qint64 settings, qint64 notices, qint64 audit);
    void errorOccurred(const QString &message);
    void recovered();

private slots:
    void poll();

private:
    void reportError(const QString &message);

    QTimer *timer = nullptr;
    std::unique_ptr<LibraryDatabase> database;
    QString lastError;
};

#endif
