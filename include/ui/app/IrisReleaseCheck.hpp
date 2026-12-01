#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStringList>
#include <QUrl>
#include <array>
#include <optional>

namespace IrisReleaseCheck {
    inline const auto api = QStringLiteral("https://api.github.com/repos/MrRodikolion/Throne-Iris/releases");
    inline const auto web = QStringLiteral("https://github.com/MrRodikolion/Throne-Iris/releases");

    enum class Failure { RateLimited, Forbidden, Unavailable };

    // GitHub uses 403 as well as 429 for rate limits. Without an explicit rate-limit signal,
    // a 403 is only an access denial; it may come from GitHub, a proxy or a shared exit IP.
    inline Failure classifyFailure(int status, const QString &remaining, const QString &retryAfter,
                                   const QString &message) {
        if (status == 429) return Failure::RateLimited;
        if (status != 403) return Failure::Unavailable;
        if (remaining.trimmed() == QLatin1String("0") || !retryAfter.trimmed().isEmpty() ||
            message.contains(QLatin1String("rate limit"), Qt::CaseInsensitive)) return Failure::RateLimited;
        return Failure::Forbidden;
    }

    // A fork revision increments on the same upstream base. The final build of a revision
    // sorts after that revision's alpha, beta and RC builds.
    using Version = std::array<int, 6>;
    inline std::optional<Version> parse(const QString &tag) {
        static const QRegularExpression re(QStringLiteral(
            R"(^[vV]?(\d+)\.(\d+)\.(\d+)(?:-iris\.(\d+))?(?:-(alpha|beta|rc)\.?(\d*))?\z)"));
        const auto match = re.match(tag);
        if (!match.hasMatch()) return {};
        Version value{};
        for (int i = 1; i <= 4; ++i) {
            if (match.captured(i).isEmpty()) continue;
            bool ok = false;
            value[i - 1] = match.captured(i).toInt(&ok);
            if (!ok) return {};
        }
        const auto stage = match.captured(5);
        value[4] = stage == QLatin1String("alpha") ? 1 : stage == QLatin1String("beta") ? 2 : stage == QLatin1String("rc") ? 3 : 4;
        if (!match.captured(6).isEmpty()) {
            bool ok = false;
            value[5] = match.captured(6).toInt(&ok);
            if (!ok) return {};
        }
        return value;
    }

    struct Release {
        Version version{};
        QString tag, notes;
        QUrl page, download;
        bool pre = false;
    };

    inline std::optional<Release> select(const QJsonArray &releases, const Version &current,
                                        bool includePre, const QStringList &suffixes) {
        std::optional<Release> best;
        for (const auto &entry : releases) {
            const auto release = entry.toObject();
            if (release.value("draft").toBool()) continue;
            const auto tag = release.value("tag_name").toString();
            const auto version = parse(tag);
            if (!version || *version <= current || (best && *version <= best->version)) continue;
            const bool pre = release.value("prerelease").toBool() || (*version)[4] < 4;
            if (pre && !includePre) continue;
            for (const auto &suffix : suffixes) {
                // The existing pack workflow gives portable Linux/macOS zips the Throne prefix.
                // Windows accepts either naming convention for Iris Setup, never a portable Windows zip.
                const auto prefix = (suffix.endsWith(QLatin1String(".zip")) || suffix == QLatin1String("-windows-universal-installer.exe")) ? QStringLiteral("Throne-") : QStringLiteral("Throne-Iris-");
                const auto name = prefix + tag + suffix;
                const auto url = web + QStringLiteral("/download/") + tag + QLatin1Char('/') + name;
                for (const auto &assetValue : release.value("assets").toArray()) {
                    const auto asset = assetValue.toObject();
                    if (asset.value("name").toString() != name || asset.value("state").toString() != QLatin1String("uploaded")
                        || asset.value("size").toDouble() <= 0 || asset.value("browser_download_url").toString() != url) continue;
                    best = Release{*version, tag, release.value("body").toString(), QUrl(web + QStringLiteral("/tag/") + tag), QUrl(url), pre};
                    break;
                }
                if (best && best->tag == tag) break;
            }
        }
        return best;
    }
}
