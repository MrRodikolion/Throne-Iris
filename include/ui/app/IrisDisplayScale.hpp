#pragma once

#include <QByteArray>
#include <QSettings>
#include <algorithm>
#include <array>
#include <cmath>

namespace IrisDisplayScale {
inline constexpr std::array steps{100, 110, 125, 150, 175, 200};
inline int normalized(int percent) {
    return std::find(steps.begin(), steps.end(), percent) != steps.end() ? percent : 100;
}
// A per-user display preference, separate from network profiles. Explicit names
// are essential: Qt consumes its scale factor while QApplication is constructed.
inline QSettings storage() {
    return QSettings(QSettings::IniFormat, QSettings::UserScope,
                     QStringLiteral("Throne-Iris"), QStringLiteral("Display"));
}
inline int read() {
    auto s = storage();
    return normalized(s.value(QStringLiteral("scalePercent"), 100).toInt());
}
inline bool write(int percent) {
    if (normalized(percent) != percent) return false;
    auto s = storage();
    if (percent == 100) s.remove(QStringLiteral("scalePercent"));
    else s.setValue(QStringLiteral("scalePercent"), percent);
    s.sync();
    return s.status() == QSettings::NoError;
}
inline int startupPercent = 100;
class Startup {
public:
    Startup() : initial_(qgetenv("QT_SCALE_FACTOR")), wasSet_(qEnvironmentVariableIsSet("QT_SCALE_FACTOR")) {
        startupPercent = read();
        if (startupPercent == 100) return;
        bool ok = false;
        const double old = initial_.toDouble(&ok);
        const double multiplier = ok && std::isfinite(old) && old > 0. ? old : 1.;
        changed_ = qputenv("QT_SCALE_FACTOR", QByteArray::number(multiplier * startupPercent / 100., 'g', 12));
    }
    Startup(const Startup &) = delete;
    Startup &operator=(const Startup &) = delete;
    void restore() {
        if (!changed_) return;
        if (wasSet_) qputenv("QT_SCALE_FACTOR", initial_);
        else qunsetenv("QT_SCALE_FACTOR");
        changed_ = false;
    }
    ~Startup() { restore(); }
private:
    QByteArray initial_;
    bool wasSet_, changed_ = false;
};
}
