#ifndef LOGWATCHER_H
#define LOGWATCHER_H

#include "model/applicationmodel.h"

class LogWatcher : public QObject {
    Q_OBJECT

    ApplicationModel* model;
    QTimer timer;
    QString clientPath;
    QString activeClientId;
    QString lastReportedState;
    std::unique_ptr<QFile> file;

signals:
    void plazaEntered();
    void labStarted();
    void labFinished();
    void izaroBattleStarted();
    void sectionFinished();
    void labExit();
    void roomChanged(QString name);
    void portalSpawned();

public:
    LogWatcher(ApplicationModel* model);

private slots:
    void work();

private:
    void parseLine(const QString line);
    static bool matchZoneEntry(const QString& logContent, QString* zoneName);
    //! Log a client-detection outcome, but only when it differs from the last one.
    void reportState(const char* state, const QString& message);
    QString findGameClientPath();
    void setActiveClient(const QString& clientId);
    bool isLogFromValidClient(const QString& clientId) const;
};

#endif // LOGWATCHER_H
