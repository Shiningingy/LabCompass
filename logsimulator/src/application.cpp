#include "stdafx.h"

#include "application.h"

Application::Application(int& argc, char** argv)
    : QApplication(argc, argv)
{
    // The strings live in common's Qt resource; a static lib needs this to register it.
    Q_INIT_RESOURCE(common);
    LogLocale::instance = new LogLocale();
    if (!LogLocale::instance->error().isEmpty())
        qCritical() << "LogLocale failed to load:" << LogLocale::instance->error();

    settings.reset(new Settings());
    settings->load();

    widget.reset(new Widget(settings.get()));
    widget->show();

    connect(widget.get(), &Widget::labStarted,
        this, &Application::onLabStarted);
    connect(widget.get(), &Widget::izaroBattleStarted,
        this, &Application::onIzaroBattleStarted);
    connect(widget.get(), &Widget::sectionFinished,
        this, &Application::onSectionFinished);
    connect(widget.get(), &Widget::labFinished,
        this, &Application::onLabFinished);
    connect(widget.get(), &Widget::roomChanged,
        this, &Application::onRoomChanged);
    connect(widget.get(), &Widget::nonLabZoneEntered,
        this, &Application::onNonLabZoneEntered);
}

/* ★ Every line below used to be a hardcoded English string, which made the simulator able to
 * exercise only the English path — so the CN matching it is supposed to test could not be
 * tested here at all. They now come from LogLocale, i.e. the same generated table LogWatcher
 * matches against. That is the point: if a string is wrong, the simulator and the watcher are
 * wrong together and the round trip still passes, so a green run means the two AGREE, not that
 * both are right. Correctness of the strings themselves is established elsewhere, by
 * cn/tools/replay_log.py running over a real client log.
 */

const LogLocale::Language* Application::lang() const
{
    if (!LogLocale::instance)
        return nullptr;
    if (const auto* l = LogLocale::instance->language(widget->getLanguage()))
        return l;
    return LogLocale::instance->language(QStringLiteral("en"));
}

void Application::onLabStarted()
{
    if (const auto* l = lang())
        addLogLine(l->startLines.value(0));
}

void Application::onIzaroBattleStarted()
{
    if (const auto* l = lang())
        addLogLine(l->battleLines.value(0));
}

void Application::onSectionFinished()
{
    if (const auto* l = lang())
        addLogLine(l->sectionLines.value(0));
}

void Application::onLabFinished()
{
    if (const auto* l = lang())
        addLogLine(l->finishLines.value(0));
}

void Application::onRoomChanged(const QString& roomName)
{
    const auto* l = lang();
    if (!l)
        return;

    // The map file and the plaza button both speak canonical English; translate to the
    // selected client's language, exactly inverting what LogWatcher will do to it.
    if (roomName == QStringLiteral("Aspirants' Plaza") && !l->plaza.isEmpty()) {
        addLogLine(l->zoneEntryLineRaw(l->plaza));
        return;
    }
    if (roomName == QStringLiteral("Aspirant's Trial") && !l->trial.isEmpty()) {
        addLogLine(l->zoneEntryLineRaw(l->trial));
        return;
    }

    const auto line = l->zoneEntryLine(roomName);
    // A name with no entry is not a lab room in this language — emit it verbatim so the
    // watcher sees a real non-lab zone entry rather than nothing at all.
    addLogLine(line.isEmpty() ? l->zoneEntryLineRaw(roomName) : line);
}

void Application::onNonLabZoneEntered()
{
    // A zone that exists in the game but is not part of the labyrinth. English is fine here in
    // any language — the point is only that the name is absent from the room table, which is
    // what makes LogWatcher emit labExit().
    if (const auto* l = lang())
        addLogLine(l->zoneEntryLineRaw(QStringLiteral("Coastal Hideout")));
}

void Application::addLogLine(const QString& s)
{
    const auto& clientId = widget->getClientId();
    const auto& line = QString("2018/01/01 00:00:00 0000000000 xxx [INFO Client %1] %2\n").arg(clientId, s);
    QFile file(QDir(widget->getClientPath()).absoluteFilePath("logs/Client.txt"));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
        return;
    file.write(line.toUtf8());
}
