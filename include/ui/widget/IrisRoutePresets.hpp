#pragma once
#include "include/configs/IrisServerRoutes.h"
#include <algorithm>

namespace IrisRoutePresets {
using IrisServerRoutes::Entry;
// No version-specific WindowsApps directories, no generic browsers or shared
// third-party CDNs. Each list is editable before it becomes a saved rule.
inline QList<Entry> all() {
    return {
        {QStringLiteral("ChatGPT"), -1, {QStringLiteral("ChatGPT.exe")},
         {QStringLiteral("chatgpt.com"), QStringLiteral("chat.com"), QStringLiteral("openai.com"),
          QStringLiteral("oaistatic.com"), QStringLiteral("oaiusercontent.com"),
          QStringLiteral("oaistatsig.com"), QStringLiteral("cdn.openaimerge.com")}, {}},
        {QStringLiteral("Codex"), -1, {QStringLiteral("codex.exe"), QStringLiteral("codex")}, {}, {}},
        {QStringLiteral("Telegram"), -1, {QStringLiteral("Telegram.exe"), QStringLiteral("telegram-desktop")},
         {QStringLiteral("telegram.org"), QStringLiteral("t.me")}, {}},
        {QStringLiteral("Discord"), -1, {QStringLiteral("Discord.exe"), QStringLiteral("Discord")},
         {QStringLiteral("discord.com"), QStringLiteral("discord.gg"), QStringLiteral("discordapp.com")}, {}}
    };
}
inline bool sameSelectors(const Entry &a, const Entry &b) {
    auto sorted = [](QStringList items) { items.sort(); return items; };
    return sorted(a.apps) == sorted(b.apps) && sorted(a.domains) == sorted(b.domains)
        && sorted(a.networks) == sorted(b.networks);
}
inline int existing(const QList<Entry> &entries, const Entry &preset) {
    for (qsizetype i = 0; i < entries.size(); ++i) if (sameSelectors(entries[i], preset)) return int(i);
    return -1;
}
}
