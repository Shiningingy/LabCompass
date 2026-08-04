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

    const auto languages = doc.object().value(QStringLiteral("languages")).toObject();
    if (languages.isEmpty()) {
        loadError = QStringLiteral("locale.json has no 'languages'");
        return;
    }
    for (const auto& code : languages.keys())
        loadLanguage(languages.value(code).toObject());

    if (roomNames.isEmpty())
        loadError = QStringLiteral("locale.json defined no rooms");
}

void LogLocale::insertAll(QSet<QString>& dest, const QJsonValue& array)
{
    const auto list = array.toArray();
    for (const auto& v : list) {
        const auto s = v.toString().trimmed();
        if (!s.isEmpty())
            dest.insert(s);
    }
}

void LogLocale::loadLanguage(const QJsonObject& lang)
{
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
        if (!localised.trimmed().isEmpty() && !canonical.isEmpty())
            roomNames.insert(localised.trimmed(), canonical);
    }

    insertAll(plazaNames, lang.value(QStringLiteral("plaza")));
    insertAll(trialNames, lang.value(QStringLiteral("trial")));
    insertAll(startLines, lang.value(QStringLiteral("start_lines")));
    insertAll(finishLines, lang.value(QStringLiteral("finish_lines")));
    insertAll(battleLines, lang.value(QStringLiteral("izaro_battle_start_lines")));
    insertAll(sectionLines, lang.value(QStringLiteral("section_finish_lines")));
    insertAll(portalLines, lang.value(QStringLiteral("portal_spawn_lines")));
}
