// Standalone Qt Widgets regression test; run with QT_QPA_PLATFORM=offscreen.
#include "include/ui/widget/IrisMotion.hpp"

#include <QApplication>
#include <QEventLoop>
#include <QProxyStyle>
#include <QTimer>
#include <cstdlib>

namespace {
class TestStyle final : public QProxyStyle {
public:
    bool animations = true;
    int styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget,
                  QStyleHintReturn *data) const override {
        if (hint == SH_Widget_Animate) return animations;
        return QProxyStyle::styleHint(hint, option, widget, data);
    }
};

void require(bool condition, const char *why) {
    if (!condition) qFatal("%s", why);
}
}

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QWidget subject;
    auto *style = new TestStyle;
    style->setParent(&subject);
    subject.setStyle(style);
    subject.show();
    const QRect geometry = subject.geometry();

    int repaints = 0;
    IrisMotion::Progress value(&subject, [&] { ++repaints; });
    value.to(1., 100);
    require(value.value() < 1., "animated hover does not jump to end");
    QEventLoop waiting;
    QTimer::singleShot(175, &waiting, &QEventLoop::quit);
    waiting.exec();
    require(value.value() == 1. && repaints > 1, "hover completes and repaints");
    require(subject.geometry() == geometry, "motion does not touch layout");
    style->animations = false;
    value.to(0., 100);
    require(value.value() == 0., "reduced motion uses immediate state");
    return EXIT_SUCCESS;
}
