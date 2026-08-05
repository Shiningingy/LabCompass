#ifndef LOGLOCALE_H
#define LOGLOCALE_H

// Explicit rather than <QtCore>: this header is included from the test target, which does not
// get common/'s precompiled stdafx.h.
#include <QHash>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QRegularExpression>
#include <QSet>
#include <QString>

/*! The strings LogWatcher matches on, for every supported client language.
 *
 * Loaded from :/locale.json, which is GENERATED — see tools/build_locale.py in the fork root.
 * Chinese comes from GGPK WorldAreas + NPCTextAudio joined on `Id`, never hand-written.
 *
 * ★ Every language is matched at once, and that is deliberate.
 *
 * The alternative — a language setting, or sniffing the client — adds a piece of state that can
 * be wrong, and when it is wrong the tool fails silently (no rooms detected, no error). The
 * string sets are disjoint across scripts, so there is nothing to disambiguate: a line either
 * is `: You have entered X.` or `: 你已进入： X。` and cannot be both. Matching both costs one
 * extra failed regex per line and removes the setting entirely.
 *
 * ★ Room lookup returns the CANONICAL ENGLISH name. Room identity is a string join against the
 * poelab map file, which is English and not ours to change, so translation happens here at the
 * log boundary and nothing downstream ever sees a localised name. For English the mapping is
 * the identity, so both languages run the same code path and the English one cannot rot.
 */
class LogLocale {
public:
    /*! One client language, in the direction needed to WRITE a log line.
     *
     * Matching merges every language (see above); emitting cannot — the logsimulator has to
     * produce one specific client's output. Both directions are built from the same
     * locale.json entry, so a string can never be right for the matcher and wrong for the
     * emitter, which is the drift that makes a simulator worse than useless.
     */
    struct Language {
        QString code;
        QString zoneEntryFormat;                  //!< e.g. ": You have entered %1."
        QHash<QString, QString> roomByCanonical;  //!< English canonical -> this language
        QString plaza;
        QString trial;
        QStringList startLines;
        QStringList finishLines;
        QStringList battleLines;
        QStringList sectionLines;
        QStringList portalLines;

        //! Log content for entering a room by its canonical English name. Empty if unknown.
        QString zoneEntryLine(const QString& canonicalEnglishName) const;
        //! Log content for entering an arbitrary zone name, already in this language.
        QString zoneEntryLineRaw(const QString& localisedName) const;
    };

    static LogLocale* instance;

    LogLocale();

    QStringList languageCodes() const;
    //! Null if the code is unknown.
    const Language* language(const QString& code) const;

    //! Zone-entry patterns, one per language. Each captures the zone name.
    const QList<QRegularExpression>& zoneEntryPatterns() const { return zonePatterns; }

    bool isPlaza(const QString& zone) const { return plazaNames.contains(zone); }
    bool isTrial(const QString& zone) const { return trialNames.contains(zone); }

    //! Canonical English name for a localised lab room name, or a null string if it is not one.
    QString canonicalRoom(const QString& zone) const { return roomNames.value(zone); }

    //! The canonical English name for the trial room, as the map file spells it.
    QString trialRoomName() const { return QStringLiteral("Aspirant's Trial"); }

    bool isStartLine(const QString& line) const { return startLines.contains(line); }
    bool isFinishLine(const QString& line) const { return finishLines.contains(line); }
    bool isIzaroBattleStartLine(const QString& line) const { return battleLines.contains(line); }
    bool isSectionFinishLine(const QString& line) const { return sectionLines.contains(line); }
    bool isPortalSpawnLine(const QString& line) const { return portalLines.contains(line); }

    //! Populated when the resource is missing or malformed; the caller should log it loudly.
    QString error() const { return loadError; }

    int roomCount() const { return roomNames.size(); }

private:
    void loadLanguage(const QString& code, const QJsonObject& lang);
    static void insertAll(QSet<QString>& dest, const QJsonValue& array);
    static QStringList toStringList(const QJsonValue& array);

    QList<Language> languages;
    QList<QRegularExpression> zonePatterns;
    QHash<QString, QString> roomNames;   // localised name -> canonical English name
    QSet<QString> plazaNames;
    QSet<QString> trialNames;
    QSet<QString> startLines;
    QSet<QString> finishLines;
    QSet<QString> battleLines;
    QSet<QString> sectionLines;
    QSet<QString> portalLines;
    QString loadError;
};

#endif // LOGLOCALE_H
