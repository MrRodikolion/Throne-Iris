#include "include/ui/widget/StartStopButton.hpp"
#include "include/ui/widget/IrisMotion.hpp"

#include <QContextMenuEvent>
#include <QEvent>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPropertyAnimation>
#include <cmath>
#include <QStyle>
#include <QFontMetrics>

#include "include/sys/KillSwitch.hpp"

StartStopButton::StartStopButton(QWidget *parent) : QToolButton(parent) {
    setFocusPolicy(Qt::StrongFocus);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_ringColor = idleRingColor();

    m_morphAnim = new QPropertyAnimation(this, "morph", this);
    m_dimAnim = new QPropertyAnimation(this, "dim", this);
    m_pressAnim = new QPropertyAnimation(this, "press", this);
    m_ringColorAnim = new QPropertyAnimation(this, "ringColor", this);

    m_spinAnim = new QPropertyAnimation(this, "spin", this);
    m_spinAnim->setStartValue(0.0);
    m_spinAnim->setEndValue(360.0);
    m_spinAnim->setDuration(3200);
    m_spinAnim->setLoopCount(-1);
    m_spinAnim->setEasingCurve(QEasingCurve::Linear);

    connect(this, &QAbstractButton::pressed, this, [this] { animate(m_pressAnim, 1.0, 110); });
    connect(this, &QAbstractButton::released, this, [this] { animate(m_pressAnim, 0.0, 160); });

    m_state = State::Disabled;
    applyState(false);
}

QSize StartStopButton::sizeHint() const {
    auto captionFont = font();
    captionFont.setBold(true);
    const QFontMetrics caption(captionFont, this);
    const int width = qMax(caption.horizontalAdvance(tr("Disconnecting…")),
                           qMax(caption.horizontalAdvance(tr("Disconnect")), caption.horizontalAdvance(tr("Connect"))));
    return {qMax(98, width + 14), 76 + caption.height()};
}

void StartStopButton::setState(State s) {
    if (s == m_state) return;
    m_state = s;
    applyState(true);
}

void StartStopButton::setMode(Mode m) {
    if (m == m_mode) return;
    m_mode = m;
    update();
}

void StartStopButton::setLock(Lock l) {
    if (l == m_lock) return;
    m_lock = l;
    updateToolTip();
    update();
}

QString StartStopButton::actionLabel() const {
    switch (m_state) {
        case State::Disabled: return tr("Choose a profile");
        case State::Idle: return tr("Connect");
        case State::Connecting: return tr("Connecting…");
        case State::Running: return tr("Disconnect");
        case State::Disconnecting: return tr("Disconnecting…");
    }
    return {};
}

void StartStopButton::updateToolTip() {
    setAccessibleName(actionLabel());
    QString tip;
    switch (m_state) {
        case State::Disabled: tip = tr("Select a profile to start"); break;
        case State::Idle: tip = tr("Start"); break;
        case State::Connecting: tip = tr("Connecting… click to stop"); break;
        case State::Running: tip = tr("Stop"); break;
        case State::Disconnecting: tip = tr("Stopping…"); break;
    }
    switch (m_lock) {
        case Lock::Hidden: break;
        case Lock::Pending: tip += "\n" + tr("Kill switch: starting…"); break;
        case Lock::Blocking: tip += "\n" + tr("Kill switch: most traffic blocked while Tun is off"); break;
        case Lock::Passing: tip += "\n" + tr("Kill switch: on"); break;
        case Lock::Fault:
            tip += "\n" + (Sys::KillSwitch::instance()->failedForIdentity() ? tr("Kill switch is blocking traffic") : tr("Kill switch is not active"));
            break;
    }
    setToolTip(tip);
}

void StartStopButton::applyState(bool animated) {
    const bool interactive = (m_state == State::Idle || m_state == State::Running || m_state == State::Connecting);
    setEnabled(interactive);
    setCursor(interactive ? Qt::PointingHandCursor : Qt::ArrowCursor);

    updateToolTip();

    const qreal morphTarget = (m_state == State::Idle || m_state == State::Disabled) ? 0.0 : 1.0;
    const qreal dimTarget = (m_state == State::Disabled) ? 0.45 : 1.0;
    const QColor ringTarget = targetRingColor();

    if (animated) {
        animate(m_morphAnim, morphTarget, 170);
        animate(m_dimAnim, dimTarget, 150);
        animate(m_ringColorAnim, ringTarget, 190);
    } else {
        m_morphAnim->stop();
        m_dimAnim->stop();
        m_ringColorAnim->stop();
        m_morph = morphTarget;
        m_dim = dimTarget;
        m_ringColor = ringTarget;
    }

    updateLoops();
    update();
}

void StartStopButton::animate(QPropertyAnimation *anim, const QVariant &to, int duration) {
    anim->stop();
    anim->setDuration(IrisMotion::enabled(this) ? duration : 0);
    anim->setEasingCurve(anim == m_pressAnim && to.toReal() == 0.0 ? QEasingCurve::OutBack : QEasingCurve::InOutCubic);
    anim->setStartValue(property(anim->propertyName().constData()));
    anim->setEndValue(to);
    anim->start();
}

void StartStopButton::setLoopRunning(QPropertyAnimation *anim, bool running) {
    if (running) {
        if (anim->state() != QAbstractAnimation::Running) anim->start();
        return;
    }
    anim->stop();
    if (anim == m_spinAnim) m_spin = 0.0;
    update();
}


void StartStopButton::updateLoops() {
    const bool spinning = m_state == State::Connecting || m_state == State::Disconnecting;
    setLoopRunning(m_spinAnim, m_shown && spinning && IrisMotion::enabled(this));
}

void StartStopButton::showEvent(QShowEvent *e) {
    QToolButton::showEvent(e);
    m_shown = true;
    updateLoops();
}

void StartStopButton::hideEvent(QHideEvent *e) {
    m_shown = false;
    setLoopRunning(m_spinAnim, false);
    QToolButton::hideEvent(e);
}

bool StartStopButton::event(QEvent *e) {
    // QWidget::event drops a disabled widget's context menu before consulting the policy, and the button is disabled when nothing can start.
    if (e->type() == QEvent::ContextMenu && !isEnabled() && contextMenuPolicy() == Qt::CustomContextMenu) {
        emit customContextMenuRequested(static_cast<QContextMenuEvent *>(e)->pos());
        return true;
    }
    // The failure kind behind a Fault can change while the lock stays Fault.
    if (e->type() == QEvent::ToolTip && m_lock == Lock::Fault) updateToolTip();
    return QToolButton::event(e);
}

void StartStopButton::changeEvent(QEvent *e) {
    switch (e->type()) {
        case QEvent::StyleChange:
        case QEvent::PaletteChange:
        case QEvent::ThemeChange:
            // The cached chrome was rendered through the old style/palette.
            m_lockCache = QPixmap();
            // Discard any in-flight transition aiming for the old palette.
            if (m_ringColorAnim) m_ringColorAnim->stop();
            setRingColor(targetRingColor());
            break;
        default:
            break;
    }
    QToolButton::changeEvent(e);
}

QColor StartStopButton::idleRingColor() const {
    return palette().color(QPalette::Active, QPalette::Link);
}

QColor StartStopButton::targetRingColor() const {
    return idleRingColor();
}

void StartStopButton::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const bool ready = m_state != State::Disabled;
    const bool running = m_state == State::Running;
    const bool busy = m_state == State::Connecting || m_state == State::Disconnecting;
    const auto accent = m_ringColor;
    const auto base = palette().color(QPalette::Button);
    const qreal solid = ready ? 1. - m_morph : 0.;
    const qreal tint = ready ? (underMouse() ? .28 : .15) : 0.;
    const auto solidFace = IrisMotion::mix(accent, palette().color(QPalette::WindowText), underMouse() ? .18 : 0.);
    const auto face = IrisMotion::mix(IrisMotion::mix(base, accent, tint), solidFace, solid);
    const QPointF c(width() / 2., 34.);
    p.save();
    p.translate(c);
    p.scale(1.0 - 0.055 * m_press, 1.0 - 0.055 * m_press);
    p.translate(-c);
    const QRectF ring(c.x() - 29, c.y() - 29, 58, 58);
    auto outer = accent;
    outer.setAlphaF(hasFocus() ? 1.0 : .48 * m_dim);
    p.setPen(QPen(outer, hasFocus() ? 2.4 : 1.0));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(ring.adjusted(-4, -4, 4, 4));
    auto border = accent;
    border.setAlphaF(.96 * m_dim);
    p.setPen(QPen(border, running ? 2.8 : ready ? 2.4 : 1.15));
    p.setBrush(face);
    p.drawEllipse(ring);

    // Only transitions animate; the actual button, tooltip, keyboard focus and lock remain unchanged.
    const auto ink = solid > .48 ? (qGray(face.rgb()) > 140 ? QColor("#11121a") : Qt::white) : accent;
    p.setOpacity(.44 + .56 * m_dim);
    p.setPen(QPen(ink, 2.2, Qt::SolidLine, Qt::RoundCap));
    p.setBrush(Qt::NoBrush);
    if (busy) {
        p.drawArc(ring.adjusted(5, 5, -5, -5), qRound((90 - 3 * m_spin) * 16), -110 * 16);
    }
    if (running) {
        p.setBrush(ink);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(c.x() - 7, c.y() - 7, 14, 14), 2, 2);
    } else {
        p.drawArc(QRectF(c.x()-9,c.y()-9,18,18), 125*16, 290*16);
        p.drawLine(c + QPointF(0,-12), c + QPointF(0,-2));
    }
    p.restore();

    const auto caption = ready ? actionLabel() : tr("No profile");
    auto captionFont = font();
    captionFont.setBold(ready);
    p.setFont(captionFont);
    p.setPen(ready ? palette().color(QPalette::ButtonText) : palette().color(QPalette::PlaceholderText));
    p.drawText(QRect(3, 69, qMax(0, width()-6), p.fontMetrics().height()+4), Qt::AlignCenter,
               p.fontMetrics().elidedText(caption, Qt::ElideRight, width()-6));
    if (m_lock != Lock::Hidden) paintLock(p, contentsRect());
}

QRectF StartStopButton::lockBox(const QRectF &area) const {
    const qreal D = qMin(area.width(), area.height());
    const qreal L = D * 0.31;
    const qreal margin = D * 0.01;
    return {area.right() - margin - L, area.bottom() - margin - L, L, L};
}

QColor StartStopButton::lockColor() const {
    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    switch (m_lock) {
        case Lock::Pending: {
            QColor neutral = palette().color(QPalette::WindowText);
            neutral.setAlpha(255);
            return neutral;
        }
        case Lock::Blocking: return dark ? QColor(0xFF, 0xC1, 0x3B) : QColor(0xC7, 0x84, 0x00);
        case Lock::Fault: return dark ? QColor(0xFF, 0x5C, 0x5C) : QColor(0xD3, 0x2F, 0x2F);
        default: return dark ? QColor(0x4A, 0xD6, 0x7E) : QColor(0x1E, 0x8E, 0x45);
    }
}

qreal StartStopButton::lockOpacity() const {
    switch (m_lock) {
        case Lock::Pending: return 0.55;
        case Lock::Passing: return 0.75;
        default: return 1.0;
    }
}

void StartStopButton::paintLock(QPainter &p, const QRectF &area) {
    const QRectF box = lockBox(area);
    const qreal L = box.width();
    const qreal pad = L * 0.34;

    const QColor window = palette().color(QPalette::Window);
    const bool dark = window.lightness() < 128;
    const QColor fill = lockColor();

    const qreal dpr = devicePixelRatioF();
    if (m_lockCache.isNull() || m_lockKeyLock != m_lock || !qFuzzyCompare(m_lockKeySize, L) || !qFuzzyCompare(m_lockKeyDpr, dpr)) {
        const qreal side = L + 2 * pad;
        QPixmap pm(QSizeF(side * dpr, side * dpr).toSize());
        pm.setDevicePixelRatio(dpr);
        pm.fill(Qt::transparent);
        QPainter lp(&pm);
        lp.setRenderHint(QPainter::Antialiasing, true);
        lp.translate(pad, pad);

        const qreal sw = L * 0.14;
        const QRectF body(L * 0.11, L * 0.45, L * 0.78, L * 0.55);
        const qreal r = L * 0.215;
        const qreal cx = L / 2;
        QPainterPath shackle;
        shackle.moveTo(cx - r, body.top() + sw / 2);
        shackle.lineTo(cx - r, sw / 2 + r);
        shackle.arcTo(QRectF(cx - r, sw / 2, 2 * r, 2 * r), 180, -180);
        shackle.lineTo(cx + r, body.top() + sw / 2);
        QPainterPathStroker stroker;
        stroker.setWidth(sw);
        stroker.setCapStyle(Qt::FlatCap);
        stroker.setJoinStyle(Qt::RoundJoin);
        QPainterPath bodyPath;
        bodyPath.addRoundedRect(body, L * 0.12, L * 0.12);
        const QPainterPath outer = stroker.createStroke(shackle).united(bodyPath);

        QPainterPath mark;
        mark.setFillRule(Qt::WindingFill);
        if (m_lock == Lock::Blocking) {
            const qreal w = L * 0.09;
            mark.addRoundedRect(QRectF(cx - w / 2, body.top() + body.height() * 0.16, w, body.height() * 0.44), w / 2, w / 2);
            mark.addEllipse(QPointF(cx, body.top() + body.height() * 0.78), w * 0.62, w * 0.62);
        } else {
            const QPointF hole(cx, body.top() + body.height() * 0.40);
            mark.addEllipse(hole, L * 0.08, L * 0.08);
            mark.addRect(QRectF(cx - L * 0.035, hole.y(), L * 0.07, body.height() * 0.32));
        }

        // A cut-out in the window colour keeps the lock apart from the ring and its glow underneath.
        QColor cutout = window;
        cutout.setAlpha(255);
        lp.setPen(QPen(cutout, qMax(1.0, L * 0.08) * 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        lp.setBrush(cutout);
        lp.drawPath(outer);

        lp.setPen(Qt::NoPen);
        lp.setBrush(fill);
        lp.drawPath(outer.subtracted(mark));

        if (m_lock == Lock::Fault) {
            lp.setPen(QPen(dark ? QColor(255, 255, 255, 220) : QColor(0x5A, 0x00, 0x00), qMax(1.0, L * 0.06),
                           Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            lp.setBrush(Qt::NoBrush);
            lp.drawPath(outer);
        }
        lp.end();

        m_lockCache = pm;
        m_lockKeyLock = m_lock;
        m_lockKeySize = L;
        m_lockKeyDpr = dpr;
    }

    p.setOpacity(lockOpacity());
    p.drawPixmap(box.topLeft() - QPointF(pad, pad), m_lockCache);
}
