// Standalone Qt GUI regression; use a temporary XDG_CONFIG_HOME.
// Pass "save 150", "check 150", "save 100" in separate processes to exercise restarts.
#include "include/ui/app/IrisDisplayScale.hpp"
#include "include/ui/widget/IrisGraphFocus.hpp"
#include "include/ui/widget/IrisRoutePresets.hpp"
#include "include/ui/widget/IrisThemeChoices.hpp"
#include <QApplication>
#include <QLabel>
#include <QScreen>
#include <QTest>
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "FAIL at %d: %s\n", __LINE__, #x); return 1; } } while (0)
int main(int argc, char **argv) {
    if (argc != 3) return 2;
    int wanted = QByteArray(argv[2]).toInt();
    if (!qEnvironmentVariableIsSet("IRIS_TEST_ISOLATED")) return 3;
    if (QByteArray(argv[1]) == "save") {
        CHECK(!IrisDisplayScale::write(-1));
        CHECK(!IrisDisplayScale::write(543));
        CHECK(IrisDisplayScale::write(wanted));
        return 0;
    }
    const auto supplied = qgetenv("QT_SCALE_FACTOR");
    const double factor = supplied.isEmpty() ? 1. : supplied.toDouble();
    IrisDisplayScale::Startup scale;
    QApplication app(argc, argv);
    scale.restore();
    CHECK(qgetenv("QT_SCALE_FACTOR") == supplied && IrisDisplayScale::read() == wanted);
    auto dpr = app.primaryScreen()->devicePixelRatio();
    CHECK(std::abs(dpr - wanted / 100. * factor) < .001);
    QComboBox first, second;
    IrisThemeChoices::populate(&first);
    IrisThemeChoices::populate(&second);
    CHECK(first.count() == 4 && second.count() == first.count());
    for (int i = 0; i < first.count(); ++i) CHECK(first.itemData(i) == second.itemData(i));
    CHECK(first.findData("IrisLinear") >= 0 && first.findData("IrisLight") >= 0 &&
          first.findData("IrisDark") >= 0 && first.findData("IrisAmoled") >= 0);
    for (auto e : IrisRoutePresets::all()) {
        CHECK(e.profile == -1 && !IrisServerRoutes::validate(e).isEmpty());
        e.profile = 7;
        CHECK(IrisServerRoutes::validate(e).isEmpty());
        QList<IrisServerRoutes::Entry> restored;
        CHECK(IrisServerRoutes::decode(IrisServerRoutes::encode({e}), restored).isEmpty() &&
              IrisRoutePresets::existing(restored, e) == 0);
        const auto compiled = IrisServerRoutes::compile(e, "fixture");
        CHECK(!compiled.isEmpty() && compiled.first().toObject().contains("process_name"));
        if (e.name == "Codex") CHECK(e.apps.contains("codex.exe") && e.domains.isEmpty());
        if (e.name == "ChatGPT") CHECK(e.apps.contains("ChatGPT.exe") && e.domains.contains("oaistatic.com") && e.domains.contains("oaistatsig.com") && e.domains.contains("cdn.openaimerge.com"));
        for (const auto &d : e.domains) CHECK(!d.contains("cloudflare") && !d.contains("stripe"));
    }
    QWidget host;
    QVBoxLayout layout(&host);
    QLabel chart("existing chart, same widget");
    layout.addWidget(&chart);
    host.show();
    for (int i = 0; i < 3; ++i) {
        IrisGraphFocus::open(&host, &chart, QStringLiteral("Traffic"));
        app.processEvents();
        auto *dialog = host.findChild<QDialog *>("irisExpandedGraph");
        CHECK(dialog && dialog->isFullScreen() && chart.window() == dialog);
        if (i == 1) dialog->close(); else QTest::keyClick(dialog, Qt::Key_Escape);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        CHECK(chart.parentWidget() == &host && layout.indexOf(&chart) == 0 && chart.isVisible());
    }
    std::printf("PASS: startup=%d%% devicePixelRatio=%.3f; external Qt scale restored; themes=4; route presets=4; expand/restore=3\n",wanted,dpr);
}
