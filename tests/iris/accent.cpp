// Standalone Qt Widgets regression test. Link ThemeManager.cpp, StartStopButton.cpp and both moc files.
// Use QT_QPA_PLATFORM=offscreen to run it without a display.
#include "include/sys/KillSwitch.hpp"
#include "include/ui/setting/ThemeManager.hpp"
#include "include/ui/widget/StartStopButton.hpp"

#include <QApplication>
#include <QEventLoop>
#include <QSettings>
#include <QTemporaryDir>
#include <QTimer>

#include <algorithm>
#include <cmath>

namespace {
QString fixturePath;

void require(bool condition, const char *why) {
    if (!condition) qFatal("%s", why);
}

double luminance(const QColor &color) {
    const auto linear = [](double channel) {
        return channel <= .04045 ? channel / 12.92 : std::pow((channel + .055) / 1.055, 2.4);
    };
    return .2126 * linear(color.redF()) + .7152 * linear(color.greenF()) + .0722 * linear(color.blueF());
}

double contrast(const QColor &a, const QColor &b) {
    const auto x = luminance(a);
    const auto y = luminance(b);
    return (std::max(x, y) + .05) / (std::min(x, y) + .05);
}

void settleAnimations() {
    QEventLoop loop;
    QTimer::singleShot(240, &loop, &QEventLoop::quit);
    loop.exec();
}
}

// Provide just the non-visual dependencies for this isolated test; the palette and widgets are production code.
namespace Configs { QString GetBasePath() { return fixturePath; } }
QString ReadFileText(const QString &) { return {}; }
Sys::KillSwitch *Sys::KillSwitch::instance() { qFatal("Accent test must not access the kill switch"); }
bool Sys::KillSwitch::failedForIdentity() const { return false; }

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QTemporaryDir fixture;
    require(fixture.isValid(), "create temporary appearance store");
    fixturePath = fixture.path();
    ThemeManager manager;
    const auto keys = ThemeManager::IrisAccentKeys();
    require(keys.size() == 5 && keys.first() == "iris", "five stable choices with a purple default");
    require(manager.GetIrisAccent() == "iris", "new profile defaults to Iris purple");

    for (const auto &theme : {"IrisLight", "IrisDark", "IrisAmoled", "IrisLinear"}) {
        manager.ApplyTheme(QString::fromLatin1(theme));
        require(manager.SetIrisAccent(QStringLiteral("iris")), "restore default");
        const auto baseline = manager.tokens;
        const auto defaultButton = app.palette().color(QPalette::Button);
        const auto defaultSelection = app.palette().color(QPalette::Highlight);
        const auto purple = app.palette().color(QPalette::Link);
        for (const auto &key : keys) {
            require(manager.SetIrisAccent(key), "store and apply a valid accent");
            const QPalette palette = app.palette();
            const auto link = palette.color(QPalette::Link);
            require(link == manager.IrisAccentPreview(key), "preview matches applied color");
            require(key == "iris" ? link == purple : link != purple, "distinct alternate accents");
            require(key == "iris" || defaultSelection != palette.color(QPalette::Highlight), "active selection retinted");
            for (const auto background : {QPalette::Window, QPalette::Base, QPalette::Button, QPalette::Highlight}) {
                require(contrast(link, palette.color(background)) >= 4.5, "accent stays readable on the Iris surfaces");
            }
            require(contrast(palette.color(QPalette::Highlight), palette.color(QPalette::HighlightedText)) >= 4.5,
                    "selected text stays readable");
            require(manager.tokens.chartSeries[0] == link && manager.tokens.runningMark == link,
                    "primary chart and running profile follow accent");
            // Tinted backgrounds can require a luminance adjustment, but never recolor status meanings.
            const auto sameHue = [](QColor a, QColor b) { return std::abs(a.hslHue() - b.hslHue()) <= 2; };
            require(sameHue(manager.tokens.danger, baseline.danger) && sameHue(manager.tokens.warning, baseline.warning)
                    && sameHue(manager.tokens.success, baseline.success) && sameHue(manager.tokens.info, baseline.info),
                    "semantic hues preserved");
            require(sameHue(manager.tokens.chartSeries[1], baseline.chartSeries[1])
                    && sameHue(manager.tokens.chartContext, baseline.chartContext), "other chart series retain their identity");
            if (key != "iris") {
                require(palette.color(QPalette::Button) != defaultButton, "alternate paper selected");
                require(QString::fromLatin1(theme) != "IrisAmoled" || palette.color(QPalette::Window) == Qt::black,
                        "AMOLED canvas stays black");
            }
            const QString latencyStyle = QStringLiteral("QLabel#irisLatencyValue { color: %1;").arg(link.name());
            require(app.styleSheet().contains(latencyStyle), "latency numbers follow the active accent");
        }
    }

    require(manager.GetIrisAccent() == "amber", "last accent saved");
    require(!manager.SetIrisAccent(QStringLiteral("invalid")), "reject unknown key");
    const QSettings saved(fixture.filePath(QStringLiteral("iris-appearance.ini")), QSettings::IniFormat);
    require(saved.value(QStringLiteral("accent")).toString() == "amber", "accent persisted to the configured profile directory");
    ThemeManager reloaded;
    reloaded.ApplyTheme(QStringLiteral("IrisLight"));
    require(reloaded.GetIrisAccent() == "amber" && app.palette().color(QPalette::Link) == reloaded.IrisAccentPreview("amber"),
            "new manager loads the stored accent under a different theme");

    StartStopButton button;
    button.show();
    for (const auto state : {StartStopButton::State::Idle, StartStopButton::State::Connecting,
                             StartStopButton::State::Running, StartStopButton::State::Disconnecting}) {
        button.setState(state);
        settleAnimations();
        require(button.ringColor() == app.palette().color(QPalette::Link), "button state keeps the chosen hue");
    }
    button.setState(StartStopButton::State::Running);
    require(reloaded.SetIrisAccent(QStringLiteral("iris")), "reset to Iris purple");
    settleAnimations();
    require(button.ringColor() == app.palette().color(QPalette::Link)
            && button.ringColor() == reloaded.IrisAccentPreview("iris"), "changing accent cannot leave an old ring color");
}
