#include <QStyle>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFont>
#include <QPalette>
#include <QColor>
#include <QMap>
#include <QScopedValueRollback>
#include <QSettings>

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
#include <QStyleHints>
#endif

#ifdef Q_OS_MACOS
#include <QEvent>
#include <QFormLayout>
#include <QWidget>
#endif

#include <algorithm>
#include <cmath>

#include "include/global/Configs.hpp"
#include "include/ui/setting/ThemeManager.hpp"

#include <QGlobalStatic>

Q_GLOBAL_STATIC(ThemeManager, themeManagerInstance)

ThemeManager *themeManager() {
    return themeManagerInstance();
}

extern QString ReadFileText(const QString &path);

struct ThemeColors {
    QColor window, windowText;
    QColor base, alternateBase;
    QColor text;
    QColor button, buttonText;
    QColor brightText;
    QColor highlight, highlightedText;
    QColor link;            // also the running row's header mark
    QColor tooltipBase, tooltipText;
    QColor placeholder;
    QColor disabledText;
    QColor runningRow;      // between the sheet's row stripes and its selection fill
};

static QPalette buildThemePalette(const ThemeColors &c) {
    QPalette p;

    const auto setAll = [&](QPalette::ColorRole role, const QColor &col) {
        p.setColor(QPalette::Active, role, col);
        p.setColor(QPalette::Inactive, role, col);
        p.setColor(QPalette::Disabled, role, col);
    };

    setAll(QPalette::Window,          c.window);
    setAll(QPalette::WindowText,      c.windowText);
    setAll(QPalette::Base,            c.base);
    setAll(QPalette::AlternateBase,   c.alternateBase);
    setAll(QPalette::Text,            c.text);
    setAll(QPalette::Button,          c.button);
    setAll(QPalette::ButtonText,      c.buttonText);
    setAll(QPalette::BrightText,      c.brightText);
    setAll(QPalette::ToolTipBase,     c.tooltipBase);
    setAll(QPalette::ToolTipText,     c.tooltipText);
    setAll(QPalette::Highlight,       c.highlight);
    setAll(QPalette::HighlightedText, c.highlightedText);
    setAll(QPalette::Link,            c.link);
    setAll(QPalette::LinkVisited,     c.link);
    setAll(QPalette::PlaceholderText, c.placeholder);

    // Frames and bevels the stylesheet doesn't cover fall back to Qt's light defaults otherwise.
    setAll(QPalette::Light,    c.button.lighter(130));
    setAll(QPalette::Midlight, c.button.lighter(115));
    setAll(QPalette::Mid,      c.button.darker(130));
    setAll(QPalette::Dark,     c.button.darker(160));
    setAll(QPalette::Shadow,   c.window.darker(180));

    // Must follow setAll(), which wrote the Disabled group too.
    p.setColor(QPalette::Disabled, QPalette::WindowText,      c.disabledText);
    p.setColor(QPalette::Disabled, QPalette::Text,            c.disabledText);
    p.setColor(QPalette::Disabled, QPalette::ButtonText,      c.disabledText);
    p.setColor(QPalette::Disabled, QPalette::HighlightedText, c.disabledText);
    p.setColor(QPalette::Disabled, QPalette::Link,            c.disabledText);

    return p;
}

// The keys define "custom theme".
static const QMap<QString, ThemeColors> &customThemes() {
    static const QMap<QString, ThemeColors> themes = [] {
        QMap<QString, ThemeColors> m;

        m["flatgray"] = {
            .window = "#FFFFFF", .windowText = "#57595B",
            .base = "#FFFFFF", .alternateBase = "#F6F6F6",
            .text = "#57595B",
            .button = "#F2F2F2", .buttonText = "#57595B",
            .brightText = "#FFFFFF",
            .highlight = "#D6D6D6", .highlightedText = "#2D2F31",
            .link = "#2A6CB0",
            .tooltipBase = "#FFFFFF", .tooltipText = "#57595B",
            .placeholder = "#9AA0A6", .disabledText = "#B0B0B0",
            .runningRow = "#CADAEB",
        };

        m["lightblue"] = {
            .window = "#EAF7FF", .windowText = "#386487",
            .base = "#FFFFFF", .alternateBase = "#DAEFFF",
            .text = "#386487",
            .button = "#DEF0FE", .buttonText = "#386487",
            .brightText = "#FFFFFF",
            .highlight = "#C0DCF2", .highlightedText = "#1B3B57",
            .link = "#1D6FB8",
            .tooltipBase = "#EAF7FF", .tooltipText = "#386487",
            .placeholder = "#7F9DB5", .disabledText = "#A6BCCE",
            .runningRow = "#B7D5ED",
        };

        m["softpink"] = {
            .window = "#FFF0FB", .windowText = "#883983",
            .base = "#FFFFFF", .alternateBase = "#FBDDF5",
            .text = "#883983",
            .button = "#FCE1F6", .buttonText = "#883983",
            .brightText = "#FFFFFF",
            .highlight = "#F1C1E7", .highlightedText = "#5A2456",
            .link = "#B92BA6",
            .tooltipBase = "#FFF0FB", .tooltipText = "#883983",
            .placeholder = "#C08BBA", .disabledText = "#CBA6C6",
            .runningRow = "#EEBFE6",
        };

        m["blacksoft"] = {
            .window = "#444444", .windowText = "#DCDCDC",
            .base = "#444444", .alternateBase = "#525252",
            .text = "#DCDCDC",
            .button = "#484848", .buttonText = "#DCDCDC",
            .brightText = "#FFFFFF",
            .highlight = "#646464", .highlightedText = "#FFFFFF",
            .link = "#5AB0FF",
            .tooltipBase = "#484848", .tooltipText = "#DCDCDC",
            .placeholder = "#9A9A9A", .disabledText = "#808080",
            .runningRow = "#4B647C",
        };

        // Mirrors the bundled darkstyle.qss.
        m["qdarkstyle"] = {
            .window = "#19232D", .windowText = "#DFE1E2",
            .base = "#19232D", .alternateBase = "#37414F",
            .text = "#DFE1E2",
            .button = "#455364", .buttonText = "#DFE1E2",
            .brightText = "#FFFFFF",
            .highlight = "#346792", .highlightedText = "#DFE1E2",
            .link = "#6FC0FF",
            .tooltipBase = "#346792", .tooltipText = "#DFE1E2",
            .placeholder = "#9DA9B5", .disabledText = "#788D9C",
            .runningRow = "#2E4A62",
        };


        m["irislight"] = {
            .window = "#FAF9FD", .windowText = "#252333",
            .base = "#FAF9FD", .alternateBase = "#FAF9FD", .text = "#252333",
            .button = "#EFEDF6", .buttonText = "#252333", .brightText = "#252333",
            .highlight = "#EEE7FC", .highlightedText = "#252333", .link = "#5737B0",
            .tooltipBase = "#EFEDF6", .tooltipText = "#252333",
            .placeholder = "#5F5B72", .disabledText = "#5F5B72", .runningRow = "#EEE7FC",
        };

        m["irisdark"] = {
            .window = "#15141C", .windowText = "#F0EDF9",
            .base = "#15141C", .alternateBase = "#15141C", .text = "#F0EDF9",
            .button = "#211F2B", .buttonText = "#F0EDF9", .brightText = "#F0EDF9",
            .highlight = "#322642", .highlightedText = "#F0EDF9", .link = "#BFA9FF",
            .tooltipBase = "#211F2B", .tooltipText = "#F0EDF9",
            .placeholder = "#B6AFC5", .disabledText = "#B6AFC5", .runningRow = "#322642",
        };

        m["irisamoled"] = {
            .window = "#000000", .windowText = "#F0EDF9",
            .base = "#000000", .alternateBase = "#000000", .text = "#F0EDF9",
            .button = "#09090C", .buttonText = "#F0EDF9", .brightText = "#F0EDF9",
            .highlight = "#1C142B", .highlightedText = "#F0EDF9", .link = "#BFA9FF",
            .tooltipBase = "#09090C", .tooltipText = "#F0EDF9",
            .placeholder = "#B6AFC5", .disabledText = "#B6AFC5", .runningRow = "#1C142B",
        };

        m["irislinear"] = {
            .window = "#010102", .windowText = "#F2F3F7",
            .base = "#121315", .alternateBase = "#010102", .text = "#F2F3F7",
            .button = "#121315", .buttonText = "#F2F3F7", .brightText = "#F2F3F7",
            .highlight = "#202232", .highlightedText = "#F2F3F7", .link = "#7B7FE8",
            .tooltipBase = "#121315", .tooltipText = "#F2F3F7",
            .placeholder = "#A6A7AA", .disabledText = "#A6A7AA", .runningRow = "#202232",
        };

        return m;
    }();
    return themes;
}

static double relLuminance(const QColor &c) {
    const auto channel = [](double v) {
        v /= 255.0;
        return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * channel(c.red()) + 0.7152 * channel(c.green()) + 0.0722 * channel(c.blue());
}

static double contrastRatio(const QColor &a, const QColor &b) {
    const double la = relLuminance(a), lb = relLuminance(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

static QColor blendToward(const QColor &from, const QColor &to, double keep) {
    return QColor::fromRgbF(from.redF()   * keep + to.redF()   * (1 - keep),
                            from.greenF() * keep + to.greenF() * (1 - keep),
                            from.blueF()  * keep + to.blueF()  * (1 - keep));
}

// Walks HSL lightness away from `surface` until the ratio is met; hue and saturation survive.
static QColor separate(QColor c, const QColor &surface, double target) {
    const int dir = relLuminance(surface) > 0.5 ? -1 : 1;
    for (int i = 0; i < 24 && contrastRatio(c, surface) < target; ++i) {
        int h, s, l, a;
        c.getHsl(&h, &s, &l, &a);
        const int next = qBound(0, l + dir * 10, 255);
        if (next == l) break;
        c.setHsl(h < 0 ? 0 : h, s, next, a); // getHsl reports -1 for achromatic; s is 0 there anyway
    }
    return c;
}

QColor ContrastSeparated(const QColor &color, const QColor &surface, double ratio) {
    return separate(color, surface, ratio);
}

QColor MutedTint(int hue, const QColor &surface) {
    const QColor muted = QColor::fromHslF(static_cast<float>(qMax(0, hue) % 360) / 360.0f, 0.38f, surface.lightnessF() < 0.5f ? 0.68f : 0.42f);
    return separate(muted, surface, 3.0);
}

static QColor paletteAccent(const QPalette &pal) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    return pal.color(QPalette::Active, QPalette::Accent);
#else
    return pal.color(QPalette::Active, QPalette::Highlight);
#endif
}

// Prefers a surface the theme already defines, so the chip looks native to it; falls back to
// stepping the window itself and mixing in a trace of accent.
static QColor selectedFill(const QPalette &pal, const QColor &surface, const QColor &onSurface,
                           const QColor &accent) {
    for (const auto role : {QPalette::AlternateBase, QPalette::Base, QPalette::Button, QPalette::Midlight}) {
        const QColor c = pal.color(QPalette::Active, role);
        if (contrastRatio(c, surface) >= 1.35 && contrastRatio(onSurface, c) >= 4.5) return c;
    }
    return blendToward(accent, separate(surface, surface, 1.5), 0.22);
}

namespace {

struct IrisAccentChoice {
    const char *key;
    const char *light;
    const char *dark;
};

constexpr std::array irisAccents{
    IrisAccentChoice{"iris", "", ""}, // Preserve each Iris theme's original purple.
    IrisAccentChoice{"blue", "#195DA8", "#87B6FF"},
    IrisAccentChoice{"teal", "#006D74", "#66DDE0"},
    IrisAccentChoice{"rose", "#982650", "#FF9BC0"},
    IrisAccentChoice{"amber", "#85500B", "#F9C277"},
};

const IrisAccentChoice *irisAccentChoice(const QString &key) {
    const auto it = std::find_if(irisAccents.begin(), irisAccents.end(), [&key](const IrisAccentChoice &choice) {
        return key == QLatin1String(choice.key);
    });
    return it == irisAccents.end() ? nullptr : &*it;
}

QString irisAppearancePath() {
    return QDir(Configs::GetBasePath()).filePath(QStringLiteral("iris-appearance.ini"));
}

QColor irisAccentFor(const IrisAccentChoice &choice, const ThemeColors &colors) {
    if (!choice.light[0]) return colors.link;
    const bool light = relLuminance(colors.window) > 0.5;
    QColor accent(light ? choice.light : choice.dark);
    for (const QColor &surface : {colors.window, colors.button, colors.base}) {
        accent = separate(accent, surface, 4.5);
    }
    return accent;
}

} // namespace

QStringList ThemeManager::IrisAccentKeys() {
    QStringList result;
    for (const auto &choice : irisAccents) result.append(QString::fromLatin1(choice.key));
    return result;
}

QString ThemeManager::GetIrisAccent() const {
    const QSettings settings(irisAppearancePath(), QSettings::IniFormat);
    const auto key = settings.value(QStringLiteral("accent")).toString();
    return irisAccentChoice(key) ? key : QStringLiteral("iris");
}

QColor ThemeManager::IrisAccentPreview(const QString &key) const {
    const auto *choice = irisAccentChoice(key);
    if (!choice) return {};
    const auto lower = current_theme.toLower();
    const auto &themes = customThemes();
    const auto irisTheme = lower.startsWith(QLatin1String("iris")) && themes.contains(lower)
        ? lower : (relLuminance(qApp->palette().window().color()) > 0.5 ? QStringLiteral("irislight") : QStringLiteral("irisdark"));
    return irisAccentFor(*choice, themes.value(irisTheme));
}

bool ThemeManager::SetIrisAccent(const QString &key) {
    if (!irisAccentChoice(key) || applying) return false;
    if (GetIrisAccent() == key) return true;
    QSettings settings(irisAppearancePath(), QSettings::IniFormat);
    settings.setValue(QStringLiteral("accent"), key);
    settings.sync();
    if (settings.status() != QSettings::NoError) return false;
    // Pass by value here: a signal receiver may inspect the manager's current theme.
    const QString selectedTheme = current_theme;
    ApplyTheme(selectedTheme, true);
    return true;
}

static ThemeTokens resolveTokens(const QPalette &pal) {
    ThemeTokens t;
    t.surface   = pal.color(QPalette::Active, QPalette::Window);
    t.onSurface = pal.color(QPalette::Active, QPalette::WindowText);

    t.accent  = separate(paletteAccent(pal), t.surface, 3.0);
    t.muted   = separate(blendToward(t.onSurface, t.surface, 0.62), t.surface, 4.0);
    t.tag     = separate(QColor(0xFB, 0x72, 0x99), t.surface, 4.0);
    t.danger  = separate(QColor(0xC6, 0x28, 0x28), t.surface, 4.5);
    // 4.5 would darken it to brown on a light surface; 3.0 keeps it reading as yellow.
    t.warning = separate(QColor(0xE0, 0x9B, 0x1A), t.surface, 3.0);
    t.success = separate(QColor(0x2E, 0x7D, 0x32), t.surface, 4.5);
    t.info    = separate(QColor(0x32, 0x99, 0xFF), t.surface, 4.0);
    const std::array<QColor, 5> series{QColor(0x2A, 0x78, 0xD6), QColor(0xEB, 0x68, 0x34), QColor(0x1B, 0xAF, 0x7A),
                                       QColor(0xE0, 0x69, 0x9A), QColor(0x5B, 0x4B, 0xC4)};
    for (size_t i = 0; i < series.size(); ++i) t.chartSeries[i] = separate(series[i], t.surface, 3.0);
    t.chartContext = separate(QColor(0x7D, 0x87, 0x96), t.surface, 3.0);
    return t;
}

// Literal hex only, so no rule here can resolve against the wrong palette or be served stale
// from QStyleSheetStyle's render-rule cache.
static QString overlayStyleSheet(const ThemeTokens &t) {
    const auto hex = [](const QColor &c) { return c.name(QColor::HexRgb); };
    QString sheet = QStringLiteral(
        "*[colorRole=\"muted\"] { color: %1; }\n"
        "*[colorRole=\"tag\"] { color: %2; }\n"
        "*[colorRole=\"danger\"] { color: %3; }\n"
        "*[colorRole=\"success\"] { color: %4; }\n"
        // The tray menu's connected status line, which TrayMenu marks :read-only.
        "QMenu::item:read-only { color: %5; }\n"
        // Colour only: any border rule makes QStyleSheetStyle replace the native frame.
        "QLineEdit[invalid=\"true\"], QLineEdit[invalid=\"true\"]:focus, QLineEdit[invalid=\"true\"]:hover,\n"
        "QPlainTextEdit[invalid=\"true\"], QTextEdit[invalid=\"true\"],\n"
        "QAbstractSpinBox[invalid=\"true\"], QAbstractSpinBox[invalid=\"true\"]:focus, QAbstractSpinBox[invalid=\"true\"]:hover { color: %3; }\n"
        // A menu-style popup paints its items under the combo's rule, as :active and never :editable or :read-only.
        "QComboBox[invalid=\"true\"]:editable, QComboBox[invalid=\"true\"]:editable:focus, QComboBox[invalid=\"true\"]:editable:hover,\n"
        "QComboBox[invalid=\"true\"]:read-only, QComboBox[invalid=\"true\"]:read-only:focus, QComboBox[invalid=\"true\"]:read-only:hover,\n"
        // Qt polishes a non-editable combo's inactive palette without :read-only.
        "QComboBox[invalid=\"true\"]:!editable:!active { color: %3; }\n"
    ).arg(hex(t.muted), hex(t.tag), hex(t.danger), hex(t.success), hex(MutedTint(t.success.hslHue(), t.surface)));
#ifdef Q_OS_MACOS
    // QMacStyle centres non-document tabs and elides them instead of scrolling.
    sheet += QStringLiteral(
        "QTabWidget::tab-bar { alignment: left; }\n"
        "QTabBar { tabbar-prefer-no-arrows: 0; tabbar-elide-mode: %1; }\n"
    ).arg(int(Qt::ElideNone));
#endif
    return sheet;
}

static QColor paneBorder(const ThemeTokens &t) {
    return separate(blendToward(t.onSurface, t.surface, 0.32), t.surface, 1.9);
}

// windows11 insets the first tab, never opens the selected one into the pane (zero base overlap) and marks it with a 45% fill.
static QString windows11TabStyleSheet(const QPalette &pal, const ThemeTokens &t) {
    const auto hex = [](const QColor &c) { return c.name(QColor::HexRgb); };
    const QColor border = paneBorder(t);
    const QColor hover = separate(blendToward(t.accent, t.surface, 0.10), t.surface, 1.10);
    QColor selected = selectedFill(pal, t.surface, t.onSurface, t.accent);
    // Readability of onSurface on the chip outranks how far the chip sits from the window.
    for (int i = 0; i < 8 && contrastRatio(t.onSurface, selected) < 4.5; ++i) {
        selected = blendToward(selected, t.surface, 0.6);
    }
    return QStringLiteral(
        "QTabWidget::pane { margin-top: 1px; border: 1px solid %1; border-radius: 4px; background: %7; }\n"
        "#profilesTableView, #masterLogBrowser, #connections { border: none; }\n"
        "QTabBar { background: transparent; qproperty-drawBase: 0; }\n"
        "QTabBar::tab {\n"
        "    background: transparent;\n"
        "    color: %2;\n"
        "    border: 1px solid %1;\n"
        "    border-radius: 4px;\n"
        "    padding: 2px 6px;\n"
        "    margin-right: 1px;\n"
        "}\n"
        "QTabBar::tab:hover:!selected { background: %3; }\n"
        "QTabBar::tab:selected { background: %4; color: %2; border: 1px solid %5; }\n"
        "QTabBar::tab:disabled { color: %6; }\n"
    ).arg(hex(border), hex(t.onSurface), hex(hover), hex(selected), hex(t.accent), hex(t.muted),
          hex(pal.color(QPalette::Active, QPalette::Base)));
}

// QMacStyle cuts its pane border where its own centred tab bar would be (clipTabBarFrame), so the sheet draws the pane.
static QString macPaneStyleSheet(const ThemeTokens &t) {
    return QStringLiteral(
        "QTabWidget::pane { border: 1px solid %1; border-radius: 6px; }\n"
        "#profilesTableView, #masterLogBrowser, #connections { border: none; }\n"
    ).arg(paneBorder(t).name(QColor::HexRgb));
}

#ifdef Q_OS_MACOS
// Rewrites only values equal to QMacStyle's form defaults: centred form, right-aligned labels, fields at size hint.
class UniformFormLayouts : public QObject {
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override {
        if (event->type() == QEvent::Polish && watched->isWidgetType()) {
            if (auto *layout = static_cast<QWidget *>(watched)->layout()) {
                normalize(qobject_cast<QFormLayout *>(layout));
                for (auto *form : layout->findChildren<QFormLayout *>()) normalize(form);
            }
        }
        return false;
    }

private:
    static void normalize(QFormLayout *form) {
        if (!form) return;
        if (form->fieldGrowthPolicy() == QFormLayout::FieldsStayAtSizeHint)
            form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        if (form->formAlignment() == (Qt::AlignHCenter | Qt::AlignTop))
            form->setFormAlignment(Qt::AlignLeft | Qt::AlignTop);
        if (form->labelAlignment() == Qt::AlignRight)
            form->setLabelAlignment(Qt::AlignLeft);
    }
};
#endif

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
// The native title bars follow the requested scheme; each request re-reads the whole platform theme, so repeats are skipped.
static void requestColorScheme(Qt::ColorScheme scheme) {
    static auto requested = Qt::ColorScheme::Unknown;
    if (scheme == requested) return;
    requested = scheme;
    qApp->styleHints()->setColorScheme(scheme);
}
#endif

void ThemeManager::ApplyTheme(const QString &theme, bool force) {
    // A scheme request re-enters through MainWindow's colorSchemeChanged handler; the outer call finishes the job.
    if (applying) return;
    const QScopedValueRollback guard(applying, true);

    if (this->system_style_name.isEmpty()) {
        this->system_style_name = qApp->style()->name();
        this->system_palette = qApp->palette();
#ifdef Q_OS_MACOS
        qApp->installEventFilter(new UniformFormLayouts(qApp));
#endif
    }

    if (this->current_theme == theme && !force) {
        return;
    }

    const auto lowerTheme = theme.toLower();
    const auto &themes = customThemes();
    const bool linear = lowerTheme == "irislinear";
    const bool leavingCustom = themes.contains(current_theme.toLower());
    const bool enteringCustom = themes.contains(lowerTheme);
    const auto baseColors = themes.value(lowerTheme);
    auto colors = baseColors;
    const bool irisTheme = enteringCustom && lowerTheme.startsWith(QLatin1String("iris"));
    if (irisTheme) {
        const auto *choice = irisAccentChoice(GetIrisAccent());
        if (choice && choice->light[0]) {
            colors.link = irisAccentFor(*choice, baseColors);
            const bool light = relLuminance(colors.window) > 0.5;
            // Start from neutral paper: an amber surface should not inherit a violet cast.
            const auto tint = [&](QColor color, double amount) {
                const int g = qGray(color.rgb());
                return blendToward(colors.link, QColor(g,g,g), amount);
            };
            if (lowerTheme != "irisamoled") {
                colors.window = tint(colors.window, .035);
                colors.base = tint(colors.base, .045);
                colors.alternateBase = tint(colors.alternateBase, .035);
            }
            colors.button = tint(colors.button, .075);
            colors.tooltipBase = colors.button;
            colors.highlight = blendToward(colors.link, colors.window, light ? 0.12 : 0.18);
            colors.runningRow = colors.highlight;
            colors.highlightedText = separate(colors.text, colors.highlight, 4.5);
        }
    }

    QString themeSheet;
    bool windows11Tabs = false;
    bool macosPane = false;

    if (enteringCustom) {
        // The whole palette goes on first, or a colour role leaks from Qt or the previous theme.
        auto palette = buildThemePalette(colors);
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
        if (irisTheme) {
            palette.setColor(QPalette::Active, QPalette::Accent, colors.link);
            palette.setColor(QPalette::Inactive, QPalette::Accent, colors.link);
            palette.setColor(QPalette::Disabled, QPalette::Accent, colors.disabledText);
        }
#endif
        qApp->setPalette(palette);
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
        // After the palette: Qt darkens a title bar only while the app palette is dark.
        requestColorScheme(colors.windowText.lightness() > colors.window.lightness() ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
#endif
        if (irisTheme) {
            const bool light = lowerTheme == "irislight";
            const bool amoled = lowerTheme == "irisamoled";
            auto border = QString::fromLatin1(linear ? "#3B3D44" : light ? "#DED9E7" : amoled ? "#302938" : "#3D3648");
            auto surface = QString::fromLatin1(linear ? "#121315" : light ? "#FFFFFF" : amoled ? "#0C0A10" : "#201D27");
            auto statusSurface = QString::fromLatin1(linear ? "#1D1E2B" : light ? "#F3EFF9" : amoled ? "#130D1C" : "#292335");
            if (GetIrisAccent() != QStringLiteral("iris")) {
                surface = colors.button.name();
                statusSurface = blendToward(colors.link, colors.button, .08).name();
                border = blendToward(colors.link, colors.button, light ? .25 : .20).name();
            }
            themeSheet = QStringLiteral(
                "QWidget { background-color: palette(window); color: palette(window-text); }"
                "QMenuBar, QMenu, QToolBar, QHeaderView::section { background: palette(button); }"
                "QPushButton, QLineEdit, QComboBox { border: 1px solid %1; border-radius: 7px; padding: 6px 9px; }"
                "QPushButton:focus, QLineEdit:focus, QComboBox:focus { border: 1px solid %2; }"
                "QHeaderView::section { border: 0; border-bottom: 1px solid %1; padding: 6px; }"
                "QTableView { background: palette(base); gridline-color: %1; }"
                "QFrame#irisProfileSidebar, QFrame#irisProfileBody { border: 0; background: palette(window); }"
                "QSplitter#irisProfilesSplit::handle { background: palette(window); width: 8px; }"
                "QSplitter#irisProfilesSplit::handle:hover { background: %1; }"
                "QListWidget#irisSourceList, QListView#irisProfileCards, QListWidget#irisServerRouteList { border: 0; background: palette(window); }"
                "QListWidget#irisSourceList::item { padding: 7px; }"
                "QListWidget#irisSourceList::item:selected { background: palette(highlight); color: palette(highlighted-text); border-left: 2px solid %2; }"
                "QLabel#irisProfilesTitle { font-size: 19px; font-weight: 700; }"
                "QFrame#irisDashboard { border: 1px solid %1; border-radius: 14px; background: "
                "qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 %3,stop:0.53 %3,stop:1 %4); }"
                "QLabel#irisConnectionState { color: %2; font-size: 12px; font-weight: 650; }"
                "QLabel#irisConnectionProfile { font-size: 19px; font-weight: 700; }"
                "QFrame#irisSettingsHero { border: 0; background: transparent; }"
                "QFrame#irisLatencyPanel { border: 0; background: palette(window); }"
                "QFrame#irisServiceRow { border: 0; border-bottom: 1px solid %1; background: palette(window); }"
                "QFrame#irisDashboard QLabel, QFrame#irisDashboard QCheckBox { background: transparent; border: 0; }"
                "QCheckBox#irisRuDefSwitch { spacing: 5px; padding: 6px 3px; font-weight: 650; }"
                "QCheckBox[irisOption=\"true\"] { spacing: 10px; padding: 3px 0; }"
                "QCheckBox#irisRuDefSwitch::indicator, QCheckBox[irisOption=\"true\"]::indicator { width: 30px; height: 16px; image: url(:/icon/iris-rudef-off.png); }"
                "QCheckBox#irisRuDefSwitch::indicator:checked, QCheckBox[irisOption=\"true\"]::indicator:checked { border: 0; border-radius: 8px; background: %2; image: url(:/icon/iris-rudef-thumb.png); }"
                "QLabel#irisDashboardTitle { font-size: 22px; font-weight: 700; }"
                "QFrame#irisSettingsCard, QFrame#irisAdvancedActions { border: 1px solid %1; border-radius: 12px; background: %3; }"
                "QFrame#irisSettingsHero QLabel, QFrame#irisSettingsCard QLabel, QFrame#irisSettingsCard QCheckBox, QFrame#irisProfileSidebar QLabel, QFrame#irisProfileBody QLabel { border: 0; background: transparent; }"
                "QFrame[irisMonitorTile=\"true\"] { border: 1px solid %1; border-radius: 12px; background: %3; }"
                "QFrame[irisMonitorTile=\"true\"] QLabel { border: 0; background: transparent; }"
                "QFrame[irisMonitorTile=\"true\"] QToolButton { border: 1px solid transparent; border-radius: 4px; padding: 3px; background: transparent; }"
                "QFrame[irisMonitorTile=\"true\"] [irisCompactHeader=\"true\"] QToolButton, QFrame[irisMonitorTile=\"true\"] QToolButton[irisCompactHeader=\"true\"] { padding: 1px 3px; }"
                "QFrame[irisMonitorTile=\"true\"] QToolButton:hover, QFrame[irisMonitorTile=\"true\"] QToolButton:checked { border-color: %1; background: palette(button); }"
                "QTreeView#connections { border: 0; background: palette(base); }"
                "QLabel#irisEmptyConnections { color: palette(placeholder-text); background: transparent; }"
                "QListWidget#irisInstalledApps { border: 1px solid %1; border-radius: 10px; background: %3; outline: 0; }"
                "QListWidget#irisInstalledApps::item { padding: 4px 6px; }"
                "QLabel#irisSectionHint, QLabel#irisLatencyHint { color: palette(placeholder-text); }"
                "QLabel#irisSectionTitle, QLabel#irisSourcesTitle, QLabel#irisProfilesTitle { font-weight: 700; }"
                "QToolButton[irisNav=\"true\"] { text-align: left; padding: 5px 12px; border: 1px solid transparent; border-bottom-color: %1; border-radius: 4px; background: transparent; }"
                "QToolButton[irisNav=\"true\"]:hover, QToolButton[irisNav=\"true\"]:focus { border-color: %2; background: palette(button); }"
                "QToolButton[irisNav=\"true\"]::menu-indicator { subcontrol-origin: padding; subcontrol-position: right center; right: 9px; }"
                "QToolButton#irisTableAction, QToolButton#irisAddSource { border: 1px solid transparent; border-radius: 6px; background: palette(button); padding: 5px 8px; }"
                "QToolButton#irisTableAction:hover, QToolButton#irisTableAction:checked, QToolButton#irisAddSource:hover { border-color: %2; }"
                "QTableView#profilesTableView { border: 1px solid %1; border-radius: 12px; alternate-background-color: %3; }"
                "QTableView#profilesTableView::item { border-bottom: 1px solid %1; padding-left: 4px; padding-right: 4px; }"
                "QCheckBox#checkBox_VPN::indicator, QCheckBox#checkBox_SystemProxy::indicator { width: 12px; height: 12px; border: 1px solid %1; border-radius: 3px; background: palette(button); }"
                "QCheckBox#checkBox_VPN::indicator:checked, QCheckBox#checkBox_SystemProxy::indicator:checked { background: %2; border-color: %2; }"
                "QLabel#irisLatencyTitle { font-weight: 700; }"
                "QLabel#irisLatencyHint { color: palette(placeholder-text); font-size: 11px; }"
                "QLabel#irisLatencyValue { color: %2; font-weight: 650; }"
                "QToolButton#irisLatencyRefresh { color: %2; background: transparent; border: 0; font-size: 17px; }"
                "QToolButton#irisLatencyRefresh:hover, QToolButton#irisLatencyRefresh:focus { border: 1px solid %1; border-radius: 5px; }"
                "QToolButton#irisLatencyEdit { color: %2; background: palette(button); border: 1px solid %1; border-radius: 4px; padding: 1px 6px; font-weight: 650; }"
                "QToolButton#irisLatencyEdit:focus { border-color: %2; }"
                "QLabel#irisLatencyEditorNotice { color: %2; }"
                "QToolButton#irisLatencyRefresh:disabled { color: palette(placeholder-text); }"
                "QFrame#irisBottomDivider { border: 0; background: %1; }"
                "QPushButton[irisPrimary=\"true\"] { background: palette(highlight); color: palette(highlighted-text); border-color: %2; font-weight: 700; }"
                "QPushButton:hover:enabled { background: palette(button); }"
                "QPushButton#irisRoutePresets { padding-right: 28px; min-width: 66px; }"
                "QPushButton#irisRoutePresets::menu-indicator { subcontrol-origin: padding; subcontrol-position: right center; right: 9px; }"
                "QPushButton#irisRoutePresets:hover:enabled, QPushButton#irisRoutePresets:pressed { border-color: %2; background: palette(button); }"
                "QPushButton[irisPrimary=\"true\"]:hover:enabled { background: %4; }"
                "QPushButton[irisPrimary=\"true\"]:focus { outline: none; border-color: palette(window-text); }"
                "QPushButton:disabled { color: palette(placeholder-text); border-color: transparent; }"
                "QTabBar::tab { border: none; border-bottom: 2px solid transparent; padding: 6px 12px; }"
                "QTabBar::tab:selected { border-bottom-color: %2; }"
            ).arg(border, colors.link.name(), surface, statusSurface);
        } else {
            themeSheet = lowerTheme == "qdarkstyle" ? ReadFileText(":/qdarkstyle/dark/darkstyle.qss")
                                                    : ReadFileText(":/qss/" + lowerTheme + ".css");
        }
    } else {
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
        // Before restyling: a style takes its palette from the platform theme, which honours the requested scheme.
        requestColorScheme(Qt::ColorScheme::Unknown);
#endif
        if (leavingCustom) {
            // Drop the outgoing sheet before restyling, or its rules paint a frame against the
            // incoming palette. A QStyleFactory style owns its own palette.
            qApp->setStyleSheet("");
            qApp->setPalette(system_palette);
        }
        const QString styleName = lowerTheme == "system" ? system_style_name : theme;
        qApp->setStyle(styleName);
        windows11Tabs = styleName.compare(QStringLiteral("windows11"), Qt::CaseInsensitive) == 0;
        macosPane = styleName.compare(QStringLiteral("macos"), Qt::CaseInsensitive) == 0;
    }

    // Inner radius of the pane's one-pixel border; square themes must also clear old masks.
    m_paneCornerRadius = macosPane ? 5 : (windows11Tabs || lowerTheme == "qdarkstyle" ? 3 : 0);

    // After setStyle(), which reinstalls the style's palette. Setting the sheet last is also
    // what clears the render-rule cache; a bare setPalette() does not.
    tokens = resolveTokens(qApp->palette());
    if (enteringCustom) {
        tokens.runningRow = colors.runningRow;
        tokens.onRunningRow = separate(colors.link, colors.runningRow, 4.5);
        tokens.runningMark = colors.link;
        const QColor light = Qt::white, dark(0x1E, 0x1E, 0x1E);
        tokens.onRunningMark = contrastRatio(light, colors.link) >= contrastRatio(dark, colors.link) ? light : dark;
    }
    if (linear) {
        themeSheet += QStringLiteral(
            "QFrame[irisMonitorTile=\"true\"] { border-radius: 4px; }"
            "QFrame#irisSettingsCard, QFrame#irisAdvancedActions { border-radius: 6px; }"
            "QListView#irisProfileCards { background: palette(base); }"
            "QLabel#irisProfilesTitle { font-size: 22px; font-weight: 700; }"
            "QFrame#irisServiceRow QLabel { background: transparent; }"
        );
    }
    if (irisTheme) tokens.chartSeries[0] = separate(colors.link, colors.window, 3.0);
    QString sheet = themeSheet + overlayStyleSheet(tokens);
    if (windows11Tabs) sheet += windows11TabStyleSheet(qApp->palette(), tokens);
    if (macosPane) sheet += macPaneStyleSheet(tokens);
    qApp->setStyleSheet(sheet);

    // Every setStyle() above - setStyleSheet() runs one itself whenever it installs or drops the
    // proxy - refills Qt's per-class platform font table (QMenu/QAbstractItemView/QMessageBox...),
    // which outranks the app font. Re-asserting the font drops the table; the second sheet call is
    // a plain repolish that re-resolves the widgets the table already stamped (#1829).
    qApp->setFont(qApp->font());
    qApp->setStyleSheet(sheet);

    current_theme = theme;
    standardIcons.clear();
    // Loaded with the restyle, so the next dialog's validation marks don't pay for them.
    for (const auto pixmap : {QStyle::SP_MessageBoxCritical, QStyle::SP_MessageBoxWarning}) standardIcon(pixmap);

    emit themeChanged(theme);
}

QIcon ThemeManager::standardIcon(QStyle::StandardPixmap pixmap) {
    auto it = standardIcons.constFind(pixmap);
    if (it == standardIcons.constEnd()) it = standardIcons.insert(pixmap, QApplication::style()->standardIcon(pixmap));
    return *it;
}
