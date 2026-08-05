#include "stdafx.h"

#include "loglocale.h"

LogLocale* LogLocale::instance = nullptr;

LogLocale::LogLocale()
{
    QFile f(QStringLiteral(":/locale.json"));
    if (!f.open(QIODevice::ReadOnly)) {
        loadError = QStringLiteral("cannot open :/locale.json");
        return;
    }

    QJsonParseError err {};
    const auto doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        loadError = QStringLiteral("locale.json is not valid JSON: %1").arg(err.errorString());
        return;
    }

    const auto langs = doc.object().value(QStringLiteral("languages")).toObject();
    if (langs.isEmpty()) {
        loadError = QStringLiteral("locale.json has no 'languages'");
        return;
    }
    for (const auto& code : langs.keys())
        loadLanguage(code, langs.value(code).toObject());

    if (roomNames.isEmpty())
        loadError = QStringLiteral("locale.json defined no rooms");
}

QStringList LogLocale::languageCodes() const
{
    QStringList codes;
    foreach (const auto& l, languages)
        codes.append(l.code);
    return codes;
}

const LogLocale::Language* LogLocale::language(const QString& code) const
{
    for (int i = 0; i < languages.size(); i++)
        if (languages[i].code == code)
            return &languages[i];
    return nullptr;
}

QString LogLocale::Language::zoneEntryLine(const QString& canonicalEnglishName) const
{
    const auto localised = roomByCanonical.value(canonicalEnglishName);
    return localised.isEmpty() ? QString() : zoneEntryLineRaw(localised);
}

QString LogLocale::Language::zoneEntryLineRaw(const QString& localisedName) const
{
    return QString(zoneEntryFormat).replace(QStringLiteral("%1"), localisedName);
}

void LogLocale::insertAll(QSet<QString>& dest, const QJsonValue& array)
{
    foreach (const auto& s, toStringList(array))
        dest.insert(s);
}

QStringList LogLocale::toStringList(const QJsonValue& array)
{
    QStringList out;
    const auto list = array.toArray();
    for (const auto& v : list) {
        const auto s = v.toString().trimmed();
        if (!s.isEmpty())
            out.append(s);
    }
    return out;
}

void LogLocale::loadLanguage(const QString& code, const QJsonObject& lang)
{
    Language entry;
    entry.code = code;
    entry.zoneEntryFormat = lang.value(QStringLiteral("zone_entry_format")).toString();
    entry.startLines = toStringList(lang.value(QStringLiteral("start_lines")));
    entry.finishLines = toStringList(lang.value(QStringLiteral("finish_lines")));
    entry.battleLines = toStringList(lang.value(QStringLiteral("izaro_battle_start_lines")));
    entry.sectionLines = toStringList(lang.value(QStringLiteral("section_finish_lines")));
    entry.portalLines = toStringList(lang.value(QStringLiteral("portal_spawn_lines")));

    const auto plazaList = toStringList(lang.value(QStringLiteral("plaza")));
    const auto trialList = toStringList(lang.value(QStringLiteral("trial")));
    entry.plaza = plazaList.value(0);
    entry.trial = trialList.value(0);

    const auto pattern = lang.value(QStringLiteral("zone_entry_regex")).toString();
    if (!pattern.isEmpty()) {
        QRegularExpression re(pattern);
        // A pattern that does not compile would silently match nothing forever, which is the
        // exact failure mode this whole layer exists to avoid.
        if (re.isValid())
            zonePatterns.append(re);
        else
            loadError = QStringLiteral("bad zone_entry_regex %1: %2")
                            .arg(pattern, re.errorString());
    }

    const auto rooms = lang.value(QStringLiteral("rooms")).toObject();
    for (const auto& localised : rooms.keys()) {
        const auto canonical = rooms.value(localised).toString().trimmed();
        if (localised.trimmed().isEmpty() || canonical.isEmpty())
            continue;
        roomNames.insert(localised.trimmed(), canonical);
        // First form wins for emission. A canonical name can have several localised forms
        // (Sanitorium Passage has two in Chinese) — matching accepts all of them, but the
        // simulator has to pick one to write.
        if (!entry.roomByCanonical.contains(canonical))
            entry.roomByCanonical.insert(canonical, localised.trimmed());
    }

    insertAll(plazaNames, lang.value(QStringLiteral("plaza")));
    insertAll(trialNames, lang.value(QStringLiteral("trial")));
    insertAll(startLines, lang.value(QStringLiteral("start_lines")));
    insertAll(finishLines, lang.value(QStringLiteral("finish_lines")));
    insertAll(battleLines, lang.value(QStringLiteral("izaro_battle_start_lines")));
    insertAll(sectionLines, lang.value(QStringLiteral("section_finish_lines")));
    insertAll(portalLines, lang.value(QStringLiteral("portal_spawn_lines")));

    languages.append(entry);
}
