#pragma once

#include <QPainter>
#include <QStyledItemDelegate>
#include <functional>
#include <utility>

// One canvas per visible row: the view's existing model still owns identity, selection and actions.
class IrisRowCard final : public QStyledItemDelegate {
public:
    struct Data { QString title, detail, badge; bool active = false; };
    using Read = std::function<Data(const QModelIndex &)>;
    IrisRowCard(QObject *parent, Read read) : QStyledItemDelegate(parent), read_(std::move(read)) {}

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &) const override {
        return {150, qMax(52, option.fontMetrics.height() * 2 + 18)};
    }

    void paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &index) const override {
        const auto data = read_(index);
        const bool selected = o.state.testFlag(QStyle::State_Selected);
        const bool focused = o.state.testFlag(QStyle::State_HasFocus);
        const auto box = o.rect.adjusted(4, 3, -4, -3);
        if (box.width() <= 24) return;
        p->save();
        p->setClipRect(o.rect);
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(selected || focused || data.active ? o.palette.highlight().color() : o.palette.mid().color());
        p->setBrush(selected ? o.palette.highlight() : o.palette.base());
        p->drawRoundedRect(box, 10, 10);

        const auto foreground = selected ? o.palette.highlightedText().color() : o.palette.text().color();
        auto strong = o.font;
        strong.setBold(true);
        p->setFont(strong);
        p->setPen(foreground);
        const int badgeWidth = data.badge.isEmpty() ? 0 :
            qMin(box.width() / 3, p->fontMetrics().horizontalAdvance(data.badge) + 20);
        const int left = box.left() + 11;
        const int width = qMax(0, box.width() - 22 - badgeWidth);
        const int half = box.height() / 2;
        const int top = data.detail.isEmpty() ? box.top() : box.top() + 2;
        const int titleHeight = data.detail.isEmpty() ? box.height() : half;
        p->drawText(QRect(left, top, width, titleHeight), Qt::AlignVCenter,
                    p->fontMetrics().elidedText(data.title, Qt::ElideRight, width));
        p->setFont(o.font);
        if (!data.detail.isEmpty()) {
            p->setPen(selected ? foreground : o.palette.color(QPalette::PlaceholderText));
            p->drawText(QRect(left, box.top() + half, width, half - 2), Qt::AlignVCenter,
                        p->fontMetrics().elidedText(data.detail, Qt::ElideRight, width));
        }
        if (badgeWidth >= 24) {
            const int height = qMin(box.height() - 4, p->fontMetrics().height() + 8);
            const QRect badge(box.right() - 9 - badgeWidth, box.center().y() - height / 2, badgeWidth, height);
            auto tint = selected ? foreground : o.palette.highlight().color();
            tint.setAlpha(selected ? 45 : 28);
            p->setPen(Qt::NoPen);
            p->setBrush(tint);
            p->drawRoundedRect(badge, height / 2.0, height / 2.0);
            p->setPen(foreground);
            p->drawText(badge, Qt::AlignCenter,
                        p->fontMetrics().elidedText(data.badge, Qt::ElideRight, badgeWidth - 12));
        }
        p->restore();
    }

private:
    Read read_;
};
