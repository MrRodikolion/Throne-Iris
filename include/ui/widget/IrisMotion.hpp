#pragma once

#include <QColor>
#include <QStyle>
#include <QVariantAnimation>
#include <QWidget>
#include <functional>

namespace IrisMotion {

inline bool enabled(const QWidget *widget) {
    return widget->style()->styleHint(QStyle::SH_Widget_Animate, nullptr, widget) != 0;
}

inline QColor mix(const QColor &from, const QColor &to, qreal fraction) {
    return QColor::fromRgbF(from.redF() + (to.redF() - from.redF()) * fraction,
                            from.greenF() + (to.greenF() - from.greenF()) * fraction,
                            from.blueF() + (to.blueF() - from.blueF()) * fraction,
                            from.alphaF() + (to.alphaF() - from.alphaF()) * fraction);
}

// One short tween per control. Its client decides what paint region to invalidate.
class Progress {
public:
    Progress(QWidget *widget, std::function<void()> repaint) : widget_(widget), repaint_(std::move(repaint)) {
        animation_.setEasingCurve(QEasingCurve::OutCubic);
        QObject::connect(&animation_, &QVariantAnimation::valueChanged, widget_, [this](const QVariant &value) {
            value_ = value.toReal();
            repaint_();
        });
    }

    qreal value() const { return value_; }

    void jump(qreal value) {
        animation_.stop();
        value_ = value;
        repaint_();
    }

    void to(qreal target, int ms = 130) {
        animation_.stop();
        if (!enabled(widget_) || !widget_->isVisible() || qFuzzyCompare(value_, target)) {
            jump(target);
            return;
        }
        animation_.setStartValue(value_);
        animation_.setEndValue(target);
        animation_.setDuration(ms);
        animation_.start();
    }

private:
    QWidget *widget_;
    std::function<void()> repaint_;
    QVariantAnimation animation_;
    qreal value_ = 0.0;
};
}
