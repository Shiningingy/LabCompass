#include "stdafx.h"

#include "loglocale.h"
#include "logwatcher.h"

#ifdef Q_OS_WIN
#include "psapi.h"
#include "windows.h"
#endif

/* ★ Every string this file used to hardcode now lives in :/locale.json — see loglocale.h and
 * tools/build_locale.py. Two reasons, and only the first is about Chinese:
 *
 *   1. The strings were English-only, so nothing matched on any other client.
 *   2. ★ The room test was `roomName.split(' ')` then `affixes.size() == 2` against a 6x8
 *      prefix/suffix grid. Chinese room names contain no spaces, so a CN name yields ONE token,
 *      the test fails, and the room falls through to labExit() — every room entry would have
 *      read as leaving the labyrinth. That is structural, not lexical: translating the two word
 *      lists would not have fixed it. Whole-name lookup replaces it, and it also drops the 24
 *      of 48 grid combinations the game never actually ships.
 *
 * The lookup returns the CANONICAL ENGLISH name, because room identity is a string join against
 * the poelab map file and that file is English. Nothing downstream of this function ever sees a
 * localised name.
 */
static const QRegularExpression LOG_REGEX { "^\\d+/\\d+/\\d+ \\d+:\\d+:\\d+.*?\\[.*?(\\d+)\\] (.*)$" };

LogWatcher::LogWatcher(ApplicationModel* model)
{
    this->model = model;
    clientPath = model->get_settings()->get_poeClientPath();
    file.reset(new QFile(QDir(clientPath).filePath("logs/Client.txt")));

    timer.setInterval(1000);
    timer.setSingleShot(false);
    timer.start();
    connect(&timer, &QTimer::timeout,
        this, &LogWatcher::work);
}

void LogWatcher::work()
{
    // reset file if client path settings have changed
    auto newClientPath = model->get_settings()->get_poeClientPath();
    if (clientPath != newClientPath) {
        clientPath = newClientPath;
        file.reset(new QFile(QDir(clientPath).filePath("logs/Client.txt")));
    }

    // attempt to open file
    if (!file->isOpen()) {
        if (!file->open(QIODevice::ReadOnly)) {

            // try to detect client
            clientPath = findGameClientPath();
            if (clientPath.isEmpty()) {
                model->update_logFileOpen(false);
                return;
            }
            file.reset(new QFile(QDir(clientPath).filePath("logs/Client.txt")));
            if (!file->open(QIODevice::ReadOnly)) {
                model->update_logFileOpen(false);
                return;
            }
            model->get_settings()->set_poeClientPath(clientPath);
        }
        model->update_logFileOpen(true);
        file->seek(file->size());
    }

    while (true) {
        auto line = file->readLine();
        if (line.isEmpty()) {
            break;
        }
        parseLine(QString::fromUtf8(line).trimmed());
    }
}

bool LogWatcher::matchZoneEntry(const QString& logContent, QString* zoneName)
{
    foreach (const auto& pattern, LogLocale::instance->zoneEntryPatterns()) {
        const auto m = pattern.match(logContent);
        if (m.hasMatch()) {
            *zoneName = m.captured(1).trimmed();
            return true;
        }
    }
    return false;
}

void LogWatcher::parseLine(const QString line)
{
    auto logMatch = LOG_REGEX.match(line);
    if (logMatch.hasMatch()) {
        auto clientId = logMatch.captured(1);

        auto logContent = logMatch.captured(2).trimmed();
        const auto* locale = LogLocale::instance;

        QString zoneName;
        const bool isZoneEntry = matchZoneEntry(logContent, &zoneName);

        if (locale->isStartLine(logContent)) {
            setActiveClient(clientId);
            emit labStarted();

        } else if (isZoneEntry) {
            if (locale->isPlaza(zoneName)) {
                setActiveClient(clientId);
                emit plazaEntered();

            } else if (locale->isTrial(zoneName)) {
                if (isLogFromValidClient(clientId)) {
                    emit roomChanged(locale->trialRoomName());
                }

            } else {
                // Canonical English name, or null if this is not a labyrinth room at all.
                const auto canonical = locale->canonicalRoom(zoneName);
                if (isLogFromValidClient(clientId)) {
                    if (canonical.isEmpty())
                        emit labExit();
                    else
                        emit roomChanged(canonical);
                }
            }

        } else if (locale->isFinishLine(logContent)) {
            if (isLogFromValidClient(clientId)) {
                emit sectionFinished();
                emit labFinished();
            }

        } else if (locale->isIzaroBattleStartLine(logContent)) {
            if (isLogFromValidClient(clientId)) {
                emit izaroBattleStarted();
            }

        } else if (locale->isSectionFinishLine(logContent)) {
            if (isLogFromValidClient(clientId)) {
                emit sectionFinished();
            }

        } else if (locale->isPortalSpawnLine(logContent)) {
            if (isLogFromValidClient(clientId)) {
                emit portalSpawned();
            }
        }
    }
}

QString LogWatcher::findGameClientPath()
{
#ifdef Q_OS_WIN
    auto hwnd = FindWindowA("POEWindowClass", nullptr);
    if (!hwnd) {
        return QString();
    }

    DWORD pid;
    GetWindowThreadProcessId(hwnd, &pid);

    auto handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!handle)
        return QString();

    char buf[1024];
    auto r = GetModuleFileNameExA(handle, NULL, buf, 1024);
    QString path = r ? QFileInfo(QString(buf)).dir().absolutePath() : QString();

    CloseHandle(handle);
    return path;
#else
    return QString();
#endif
}

void LogWatcher::setActiveClient(const QString& clientId)
{
    activeClientId = clientId;
}

bool LogWatcher::isLogFromValidClient(const QString& clientId) const
{
    return !model->get_settings()->get_multiclientSupport() || clientId == activeClientId;
}
