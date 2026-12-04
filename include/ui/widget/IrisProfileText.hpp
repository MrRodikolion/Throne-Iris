#pragma once
#include <QPainter>
#include <QTextBoundaryFinder>
#include <QTextLayout>
#include <QtMath>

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

inline qsizetype leadingEmojiEnd(const QString &s) {
    if (s.isEmpty()) return 0;
    QTextBoundaryFinder bounds(QTextBoundaryFinder::Grapheme, s);
    const auto end = bounds.toNextBoundary();
    if (end <= 0) return 0;
    const auto glyph = s.left(end);
    const auto scalars = glyph.toUcs4();
    const auto first = scalars.front();
    return (first >= 0x1f000 && first <= 0x1faff)
        || glyph.contains(QChar(0xfe0f)) ? end : 0;
}

inline int emojiWidth(const QString &glyph, const QPainter *p) {
    const QFontMetricsF fm(p->font(), p->device());
    return qCeil(qMax(fm.height(), qMax(fm.horizontalAdvance(glyph), fm.boundingRect(glyph).width())));
}

inline int emojiGap(const QPainter *p) {
    return qMax(4, p->fontMetrics().horizontalAdvance(QLatin1Char(' ')));
}

inline void paintRun(QPainter *p, const QRect &box, const QString &shown) {
    if (shown.isEmpty() || box.width() <= 0) return;
    QTextLayout layout(shown, p->font(), p->device());
    layout.beginLayout();
    auto line = layout.createLine();
    if (!line.isValid()) { layout.endLayout(); return; }
    line.setLineWidth(box.width());
    layout.endLayout();
    p->save();
    p->setClipRect(box, Qt::IntersectClip);
    line.draw(p, QPointF(box.left(), box.top() + (box.height() - line.height()) / 2.));
    p->restore();
}

inline void paint(QPainter *p, const QRect &box, const QString &name) {
    if (box.width() <= 0) return;
    const auto split = leadingEmojiEnd(name);
    if (!split) {
        paintRun(p, box, elide(name, p->font(), p->device(), box.width()));
        return;
    }
    // Mixed color emoji/Cyrillic fallback on Windows can paint past the measured
    // advance. Give the entire emoji grapheme its own clipped slot and keep the
    // adjacent name outside that slot, without replacing or dropping the emoji.
    const auto glyph = name.left(split);
    const int reserved = qMin(box.width(), emojiWidth(glyph, p));
    paintRun(p, QRect(box.topLeft(), QSize(reserved, box.height())), glyph);
    const auto remainder = box.adjusted(reserved + emojiGap(p), 0, 0, 0);
    const auto label = name.mid(split).trimmed();
    paintRun(p, remainder, elide(label, p->font(), p->device(), remainder.width()));
}
}
