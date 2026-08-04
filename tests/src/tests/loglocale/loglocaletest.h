#ifndef LOGLOCALETEST_H
#define LOGLOCALETEST_H

#include <QtTest>

class LogLocaleTest : public QObject {
    Q_OBJECT

public:
    LogLocaleTest(QObject* parent = nullptr);

private slots:
    void loadsCleanly();

    void zoneEntry_data();
    void zoneEntry();

    void dialogue_data();
    void dialogue();
};

#endif // LOGLOCALETEST_H
