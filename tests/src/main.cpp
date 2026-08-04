#include "helper/roompresethelper.h"
#include "loglocale.h"
#include "tests/loglocale/loglocaletest.h"
#include "tests/labyrinthdata/labyrinthdataloadtest.h"
#include "tests/labyrinthdata/labyrinthdataroomistrialtest.h"
#include "tests/labyrinthmodel/labyrinthmodelpropertiestest.h"
#include "tests/testdataavailabletest.h"
#include <QtTest>
#include <memory>

// Upstream ran `QTest::qExec(obj)` with no argc/argv and built this target WIN32, so the suite
// reported nothing at all and passed or failed only through its exit code. Two separate causes,
// both fixed here and in tests/CMakeLists.txt:
//
//  1. WIN32 made it a GUI-subsystem binary with no console attached.
//  2. ★ Even as a console app, QTest's default logger is SILENT on this toolchain. It writes to
//     the C `stdout` FILE* inside Qt5Test.dll, and under Qt 5.15 + MinGW 8.1 that never reaches
//     this process's console — verified: a plain fprintf(stderr) from main() prints, `-o -,txt`
//     (log to stdout) prints nothing, `-o <file>,txt` writes correctly.
//
// So each suite logs to its own file — one shared file would be truncated by the next qExec,
// which reopens it "wt" — and we echo the lot to stderr, which does reach the console.

namespace {

int runSuite(QObject* test, const char* name, QList<QByteArray>& logs)
{
    const QString logFile = QStringLiteral("test-%1.log").arg(QString::fromLatin1(name));

    QByteArray arg0 = QByteArrayLiteral("tests");
    QByteArray arg1 = QByteArrayLiteral("-o");
    QByteArray arg2 = (logFile + QStringLiteral(",txt")).toLocal8Bit();
    char* args[] = { arg0.data(), arg1.data(), arg2.data() };

    const int result = QTest::qExec(test, 3, args);

    QFile f(logFile);
    if (f.open(QIODevice::ReadOnly))
        logs.append(f.readAll());
    else
        logs.append(QByteArrayLiteral("(no log produced by ") + name + ')');

    return result;
}

void report(const QList<QByteArray>& logs)
{
    foreach (const QByteArray& log, logs)
        fprintf(stderr, "%s\n", log.constData());
    fflush(stderr);
}

}

int main(int argc, char** argv)
{
    Q_UNUSED(argc)
    Q_UNUSED(argv)

    Q_INIT_RESOURCE(common);
    RoomPresetHelper::instance = new RoomPresetHelper();
    LogLocale::instance = new LogLocale();

    QList<QByteArray> logs;

    // Every other suite assumes the map fixtures are present, so this one gates the rest.
    if (int r = runSuite(std::make_unique<TestDataAvailableTest>().get(), "data-available", logs)) {
        report(logs);
        return r;
    }

    int failures = 0;
    failures += runSuite(std::make_unique<LogLocaleTest>().get(), "locale", logs);
    failures += runSuite(std::make_unique<LabyrinthDataLoadTest>().get(), "labyrinthdata-load", logs);
    failures += runSuite(std::make_unique<LabyrinthDataRoomIsTrialTest>().get(), "labyrinthdata-istrial", logs);
    failures += runSuite(std::make_unique<LabyrinthModelPropertiesTest>().get(), "labyrinthmodel-properties", logs);

    report(logs);
    return failures;
}
