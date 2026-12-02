#pragma once
#include <QPainter>
#include <QTextBoundaryFinder>
#include <QTextLayout>

namespace IrisProfileText {
// Measure and paint on the same device using Qt's shaped glyph runs (including
// the fallback emoji font). Never truncate a UTF-16 string through a grapheme.
inline QString elide(const QString &s, const QFont &font, const QPaintDevice *device, int width) {
    if (s.isEmpty() || width <= 0) return {};
    const QString dots(QChar(0x2026));
    const auto advance = [&](const QString &t) {
        QTextLayout layout(t, font, device);
        layout.beginLayout();
        auto line = layout.createLine();
        layout.endLayout();
        return line.isValid() ? line.naturalTextWidth() : 0.;
    };
    if (advance(s) <= width) return s;
    if (advance(dots) > width) return {};
    QTextBoundaryFinder bounds(QTextBoundaryFinder::Grapheme, s);
    qsizetype low = 0, high = s.size();
    while (high - low > 1) {
        const auto mid = low + (high - low) / 2;
        bounds.setPosition(mid);
        const auto cut = bounds.isAtBoundary() ? mid : bounds.toPreviousBoundary();
        if (cut <= low) {
            bounds.setPosition(low);
            const auto next = bounds.toNextBoundary();
            if (next < 0 || next >= high || advance(s.left(next) + dots) > width) break;
            low = next;
        } else if (advance(s.left(cut) + dots) <= width) low = cut;
        else high = cut;
    }
    return s.left(low) + dots;
}

inline void paint(QPainter *p, const QRect &box, const QString &name) {
    const QString shown = elide(name, p->font(), p->device(), box.width());
    if (shown.isEmpty()) return;
    QTextLayout layout(shown, p->font(), p->device());
    layout.beginLayout();
    auto line = layout.createLine();
    line.setLineWidth(box.width());
    layout.endLayout();
    p->save();
    p->setClipRect(box, Qt::IntersectClip);
    line.draw(p, QPointF(box.left(), box.top() + (box.height() - line.height()) / 2.));
    p->restore();
}
}
