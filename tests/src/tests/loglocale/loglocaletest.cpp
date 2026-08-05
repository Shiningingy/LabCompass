#include "loglocaletest.h"

#include "loglocale.h"

/* Guards the CN log-matching layer. Every case here is a string that a real client actually
 * writes — the Chinese ones were read off a 403 MB CN Client.txt and cross-checked against
 * GGPK (see FINDINGS-02-cn-strings.md), not translated.
 *
 * The failure this exists to catch is silent: if the zone regex, the room table or a dialogue
 * line is wrong, nothing errors — the tool simply never detects a room, forever.
 */

namespace {

//! What LogWatcher would resolve a zone-entry line to. Mirrors parseLine's branch order.
enum Resolution { Plaza, Trial, Room, NotLab, NoMatch };

Resolution resolve(const QString& logContent, QString* canonical)
{
    const auto* locale = LogLocale::instance;
    foreach (const auto& pattern, locale->zoneEntryPatterns()) {
        const auto m = pattern.match(logContent);
        if (!m.hasMatch())
            continue;
        const auto zone = m.captured(1).trimmed();
        if (locale->isPlaza(zone))
            return Plaza;
        if (locale->isTrial(zone)) {
            *canonical = locale->trialRoomName();
            return Trial;
        }
        const auto room = locale->canonicalRoom(zone);
        if (room.isEmpty())
            return NotLab;
        *canonical = room;
        return Room;
    }
    return NoMatch;
}

}

LogLocaleTest::LogLocaleTest(QObject* parent)
    : QObject(parent)
{
}

void LogLocaleTest::loadsCleanly()
{
    QVERIFY(LogLocale::instance != nullptr);
    QCOMPARE(LogLocale::instance->error(), QString());
    // 24 English rooms + 25 Chinese (Sanitorium Passage has two CN forms).
    QCOMPARE(LogLocale::instance->roomCount(), 49);
}

void LogLocaleTest::zoneEntry_data()
{
    QTest::addColumn<QString>("logContent");
    QTest::addColumn<int>("resolution");
    QTest::addColumn<QString>("canonical");

    QTest::newRow("en room")
        << ": You have entered Estate Path." << int(Room) << "Estate Path";
    QTest::newRow("en room 2")
        << ": You have entered Sepulchre Halls." << int(Room) << "Sepulchre Halls";
    QTest::newRow("en plaza")
        << ": You have entered Aspirants' Plaza." << int(Plaza) << QString();
    QTest::newRow("en trial")
        << ": You have entered Aspirant's Trial." << int(Trial) << "Aspirant's Trial";
    QTest::newRow("en hideout is not lab")
        << ": You have entered Coastal Hideout." << int(NotLab) << QString();

    // ★ The names below are the ones a compositional reading gets WRONG:
    // 领地 is Domain (not Estate) and 庄园 is Estate (not Mansion).
    QTest::newRow("ch room 领地步道 = Domain Walkways")
        << QString::fromUtf8(": 你已进入： 领地步道。") << int(Room) << "Domain Walkways";
    QTest::newRow("ch room 庄园小径 = Estate Path")
        << QString::fromUtf8(": 你已进入： 庄园小径。") << int(Room) << "Estate Path";
    QTest::newRow("ch room 豪宅大厅 = Mansion Halls")
        << QString::fromUtf8(": 你已进入： 豪宅大厅。") << int(Room) << "Mansion Halls";

    // ★ Sanitorium Passage has two CN names and BOTH occur in a real log. Taking the more
    // common one would make every entry into the other read as leaving the labyrinth.
    QTest::newRow("ch 病栋过道 = Sanitorium Passage")
        << QString::fromUtf8(": 你已进入： 病栋过道。") << int(Room) << "Sanitorium Passage";
    QTest::newRow("ch 病栋小径 = Sanitorium Passage too")
        << QString::fromUtf8(": 你已进入： 病栋小径。") << int(Room) << "Sanitorium Passage";

    // The CN plaza name carries a difficulty hint in the game data itself, and the log only
    // ever shows the long form.
    QTest::newRow("ch plaza with parenthetical")
        << QString::fromUtf8(": 你已进入： 试炼者广场（难度较大，建议高于当前地图等级5级后尝试）。")
        << int(Plaza) << QString();
    QTest::newRow("ch trial")
        << QString::fromUtf8(": 你已进入： 升华试炼。") << int(Trial) << "Aspirant's Trial";

    // ★ Non-lab zones that share morphemes with lab rooms. A substring or compositional
    // matcher fires on all of these; whole-name lookup must not.
    QTest::newRow("ch hideout 墓穴藏身处 is not lab")
        << QString::fromUtf8(": 你已进入： 墓穴藏身处。") << int(NotLab) << QString();
    QTest::newRow("ch act zone 豪宅 is not lab")
        << QString::fromUtf8(": 你已进入： 豪宅。") << int(NotLab) << QString();
    QTest::newRow("ch 神圣大教堂 is not lab")
        << QString::fromUtf8(": 你已进入： 神圣大教堂。") << int(NotLab) << QString();
    QTest::newRow("ch hideout 苍翠藏身处 is not lab")
        << QString::fromUtf8(": 你已进入： 苍翠藏身处。") << int(NotLab) << QString();

    QTest::newRow("unrelated line")
        << ": Trade accepted." << int(NoMatch) << QString();
}

void LogLocaleTest::zoneEntry()
{
    QFETCH(QString, logContent);
    QFETCH(int, resolution);
    QFETCH(QString, canonical);

    QString got;
    const auto r = resolve(logContent, &got);
    QCOMPARE(int(r), resolution);
    if (!canonical.isEmpty())
        QCOMPARE(got, canonical);
}

void LogLocaleTest::dialogue_data()
{
    QTest::addColumn<QString>("line");
    QTest::addColumn<QString>("group");

    QTest::newRow("en start") << "Izaro: Ascend with precision." << "start";
    QTest::newRow("en finish") << "Izaro: I die for the Empire!" << "finish";
    QTest::newRow("en battle")
        << "Izaro: Slowness lends strength to one's enemies." << "battle";
    QTest::newRow("en section") << "Izaro: Such resilience!" << "section";
    QTest::newRow("en portal") << ": A portal to Izaro appears." << "portal";

    // Izaro is 伊泽洛 — read off a real log, 2610 utterances. Not 伊扎洛.
    QTest::newRow("ch start")
        << QString::fromUtf8("伊泽洛: 精确的上升。") << "start";
    QTest::newRow("ch finish")
        << QString::fromUtf8("伊泽洛: 我为了帝国而死!") << "finish";
    QTest::newRow("ch battle")
        << QString::fromUtf8("伊泽洛: 迟缓将助长敌人的实力") << "battle";
    QTest::newRow("ch section")
        << QString::fromUtf8("伊泽洛: 我看到了你的韧性，年轻人!") << "section";
    QTest::newRow("ch portal")
        << QString::fromUtf8(": 通往伊泽洛出现的传送门。") << "portal";

    // The two CN lines that are plausible translations of each other's English — the reason
    // the dialogue table is built by joining on Id rather than by reading.
    QTest::newRow("ch tyranny (finish, not battle)")
        << QString::fromUtf8("伊泽洛: 暴政，似乎是每个王朝都不可避免的终点。") << "finish";
}

void LogLocaleTest::dialogue()
{
    QFETCH(QString, line);
    QFETCH(QString, group);

    const auto* l = LogLocale::instance;
    QCOMPARE(l->isStartLine(line), group == "start");
    QCOMPARE(l->isFinishLine(line), group == "finish");
    QCOMPARE(l->isIzaroBattleStartLine(line), group == "battle");
    QCOMPARE(l->isSectionFinishLine(line), group == "section");
    QCOMPARE(l->isPortalSpawnLine(line), group == "portal");
}

/* ★ Emitter/matcher round trip.
 *
 * The logsimulator writes its log lines from the same table LogWatcher reads, which is what
 * stops the two drifting apart — but that only holds if the emit and match directions really
 * are inverses, and they are built from different fields (zone_entry_format vs
 * zone_entry_regex, roomByCanonical vs rooms). This walks every room in every language through
 * emit-then-match and requires the canonical name to survive the trip.
 *
 * ⚠️ What it does NOT prove: that the strings are what the game writes. Emitter and matcher can
 * be wrong together and still round-trip cleanly. That half is established outside the test
 * suite, by cn/tools/replay_log.py over a real client log.
 */
void LogLocaleTest::emitterRoundTrip_data()
{
    QTest::addColumn<QString>("language");
    QTest::addColumn<QString>("canonical");

    const auto* locale = LogLocale::instance;
    foreach (const auto& code, locale->languageCodes()) {
        const auto* lang = locale->language(code);
        if (!lang)
            continue;
        foreach (const auto& canonical, lang->roomByCanonical.keys())
            QTest::newRow(qPrintable(code + ": " + canonical)) << code << canonical;
    }
}

void LogLocaleTest::emitterRoundTrip()
{
    QFETCH(QString, language);
    QFETCH(QString, canonical);

    const auto* lang = LogLocale::instance->language(language);
    QVERIFY(lang != nullptr);

    const auto logContent = lang->zoneEntryLine(canonical);
    QVERIFY2(!logContent.isEmpty(), "the emitter produced nothing for a room it claims to know");

    QString got;
    QCOMPARE(int(resolve(logContent, &got)), int(Room));
    QCOMPARE(got, canonical);
}

//! Same idea for dialogue: every line the simulator can write must be matchable as its group.
void LogLocaleTest::emitterDialogueIsMatchable_data()
{
    QTest::addColumn<QString>("line");
    QTest::addColumn<QString>("group");

    const auto* locale = LogLocale::instance;
    foreach (const auto& code, locale->languageCodes()) {
        const auto* lang = locale->language(code);
        if (!lang)
            continue;
        QList<QPair<QStringList, QString>> groups;
        groups << qMakePair(lang->startLines, QStringLiteral("start"))
               << qMakePair(lang->finishLines, QStringLiteral("finish"))
               << qMakePair(lang->battleLines, QStringLiteral("battle"))
               << qMakePair(lang->sectionLines, QStringLiteral("section"))
               << qMakePair(lang->portalLines, QStringLiteral("portal"));

        foreach (const auto& g, groups)
            for (int i = 0; i < g.first.size(); i++)
                QTest::newRow(qPrintable(QStringLiteral("%1 %2 %3").arg(code, g.second).arg(i)))
                    << g.first[i] << g.second;
    }
}

void LogLocaleTest::emitterDialogueIsMatchable()
{
    QFETCH(QString, line);
    QFETCH(QString, group);

    const auto* l = LogLocale::instance;
    QCOMPARE(l->isStartLine(line), group == "start");
    QCOMPARE(l->isFinishLine(line), group == "finish");
    QCOMPARE(l->isIzaroBattleStartLine(line), group == "battle");
    QCOMPARE(l->isSectionFinishLine(line), group == "section");
    QCOMPARE(l->isPortalSpawnLine(line), group == "portal");
}
