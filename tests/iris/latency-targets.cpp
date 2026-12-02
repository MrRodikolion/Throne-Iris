// Standalone Qt Core/Network regression test.
#include "include/ui/widget/IrisLatencyTargets.hpp"

#include <QCoreApplication>
#include <QTemporaryDir>
#include <cstdlib>

namespace {
void require(bool condition, const char *why) {
    if (!condition) qFatal("%s", why);
}
}

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    using namespace IrisLatencyTargets;
    require(defaults().size() == 5 && defaults().back().name == QStringLiteral("GitHub"), "existing five defaults");
    for (const auto &bad : {"http://example.org/", "file:///tmp/foo", "https://user:pass@example.org/",
                            "https://@example.org/", "https://example.org:8443/", "https://localhost/",
                            "https://a.localhost./", "https://127.0.0.1/", "https://[::1]/"}) {
        require(website(QString::fromLatin1(bad)).isEmpty(), "non-HTTPS, userinfo, custom port or local-only address accepted");
    }
    auto url = website(QStringLiteral(" https://EXAMPLE.org:443/docs#section "));
    require(url == QUrl(QStringLiteral("https://example.org/docs")), "normalizes HTTPS default-port URL");
    QTemporaryDir dir;
    require(dir.isValid(), "temporary settings dir");
    const auto file = dir.filePath(QStringLiteral("sites.ini"));
    const Sites user{{QStringLiteral("Документация"), url}};
    {
        QSettings storage(file, QSettings::IniFormat);
        require(load(storage) == defaults(), "fresh install uses defaults");
        require(save(storage, user), "store custom choices");
    }
    {
        QSettings storage(file, QSettings::IniFormat);
        require(load(storage) == user, "restart loads custom choices");
        require(save(storage, {}), "store deliberately empty choices");
    }
    {
        QSettings storage(file, QSettings::IniFormat);
        require(load(storage).isEmpty(), "deliberately empty list remains empty");
        require(save(storage, defaults()), "restore defaults");
    }
    QSettings restored(file, QSettings::IniFormat);
    require(load(restored) == defaults(), "standard list restored on reload");
    return EXIT_SUCCESS;
}
