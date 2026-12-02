#pragma once

#include <QCoreApplication>
#include <QHelpEvent>
#include <QListView>
#include <QMouseEvent>
#include <QPainter>
#include <QPersistentModelIndex>
#include <QToolTip>
#include <QStyledItemDelegate>
#include <functional>
#include <utility>

// One canvas per visible row: the view's existing model still owns identity, selection and actions.
class IrisRowCard final : public QStyledItemDelegate {
public:
    struct Data { QString title, detail, badge; bool active = false; bool badgeAction = false; bool badgeBusy = false; };
    using Read = std::function<Data(const QModelIndex &)>;
    IrisRowCard(QObject *parent, Read read, bool compact = false)
        : QStyledItemDelegate(parent), read_(std::move(read)), compact_(compact) {}

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &) const override {
        return compact_ ? QSize(120, qMax(35, option.fontMetrics.height() * 2 + 7))
                        : QSize(150, qMax(52, option.fontMetrics.height() * 2 + 18));
    }

    bool badgeAt(const QStyleOptionViewItem &option, const QModelIndex &index, const QPoint &point, bool includeBusy = false) const {
        if (!index.isValid()) return false;
        const auto data = read_(index);
        return (data.badgeAction || (includeBusy && data.badgeBusy)) && badgeRect(option, data.badge).contains(point);
    }

    bool helpEvent(QHelpEvent *event, QAbstractItemView *view, const QStyleOptionViewItem &option,
                   const QModelIndex &index) override {
        if (event && view && badgeAt(option, index, event->pos())) {
            QToolTip::showText(event->globalPos(), QCoreApplication::translate("MainWindow", "Test latency"), view->viewport());
            return true;
        }
        if (compact_ && event && view && index.isValid() && event->type() == QEvent::ToolTip) {
            const auto row = read_(index);
            QToolTip::showText(event->globalPos(), row.title.toHtmlEscaped()
                + QStringLiteral("<br>") + row.detail.toHtmlEscaped(), view->viewport());
            return true;
        }
        return QStyledItemDelegate::helpEvent(event, view, option, index);
    }

    void paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &index) const override {
        const auto data = read_(index);
        const bool selected = o.state.testFlag(QStyle::State_Selected);
        const bool focused = o.state.testFlag(QStyle::State_HasFocus);
        const auto box = o.rect.adjusted(3, compact_ ? 1 : 3, -3, compact_ ? -1 : -3);
        if (box.width() <= 24) return;
        p->save();
        p->setClipRect(o.rect);
        p->setRenderHint(QPainter::Antialiasing);
        const auto accent = o.palette.color(QPalette::Link);
        const auto fill = (selected || data.active) ? o.palette.highlight().color() : o.palette.window().color();
        const auto outline = focused || data.active ? accent : o.palette.mid().color();
        if (selected || data.active || focused || o.state.testFlag(QStyle::State_MouseOver)) {
            p->setPen(focused ? QPen(outline, 1.5) : QPen(Qt::NoPen));
            p->setBrush(o.state.testFlag(QStyle::State_MouseOver) && !selected && !data.active
                        ? o.palette.button().color() : fill);
            p->drawRoundedRect(box, 7, 7);
        } else {
            p->setPen(QPen(o.palette.mid().color(), .6));
            p->drawLine(box.bottomLeft(), box.bottomRight());
        }
        if (selected || data.active) {
            p->setPen(Qt::NoPen);
            p->setBrush(accent);
            p->drawRoundedRect(QRectF(box.left() + 1.5, box.top() + 9, 2.5, box.height() - 18), 1.25, 1.25);
        }

        const auto foreground = selected ? o.palette.highlightedText().color() : o.palette.text().color();
        auto strong = o.font;
        strong.setBold(true);
        p->setFont(strong);
        p->setPen(foreground);
        const auto badge = badgeRect(o, data.badge);
        const int badgeWidth = badge.width();
        const int left = box.left() + 11;
        const int width = qMax(0, box.width() - 22 - badgeWidth);
        const int half = box.height() / 2;
        const int top = data.detail.isEmpty() ? box.top() : box.top() + 2;
        const int titleHeight = data.detail.isEmpty() ? box.height() : half;
        p->drawText(QRect(left, top, width, titleHeight), Qt::AlignVCenter,
                    p->fontMetrics().elidedText(data.title, Qt::ElideRight, width));
        p->setFont(o.font);
        if (!data.detail.isEmpty()) {
            p->setPen(muted(foreground, fill));
            p->drawText(QRect(left, box.top() + half, width, half - 2), Qt::AlignVCenter,
                        p->fontMetrics().elidedText(data.detail, Qt::ElideRight, width));
        }
        if (!badge.isEmpty()) {
            const auto badgeFill = data.badgeAction ? o.palette.button().color() : fill;
            if (data.badgeAction) {
                p->setPen(QPen(o.palette.mid().color(), 0.75));
                p->setBrush(badgeFill);
                p->drawRoundedRect(badge, 5, 5);
            }
            p->setPen(data.badgeAction ? accent : foreground);
            p->drawText(badge, Qt::AlignCenter,
                        p->fontMetrics().elidedText(data.badgeBusy ? QStringLiteral("…") : data.badge, Qt::ElideRight, badgeWidth - 12));
        }
        p->restore();
    }

private:
    static QColor muted(const QColor &ink, const QColor &paper) {
        constexpr qreal strength = .83;
        return QColor::fromRgbF(ink.redF() * strength + paper.redF() * (1 - strength),
                                ink.greenF() * strength + paper.greenF() * (1 - strength),
                                ink.blueF() * strength + paper.blueF() * (1 - strength));
    }

    QRect badgeRect(const QStyleOptionViewItem &option, const QString &text) const {
        if (text.isEmpty()) return {};
        const auto box = option.rect.adjusted(4, 3, -4, -3);
        auto strong = option.font;
        strong.setBold(true);
        const int width = qMin(box.width() / 3, QFontMetrics(strong).horizontalAdvance(compact_ ? QStringLiteral("9999 ms") : text) + (compact_ ? 12 : 20));
        const int height = qMin(box.height() - 4, option.fontMetrics.height() + 8);
        if (width < 24 || height <= 0) return {};
        return {box.right() - 9 - width, box.center().y() - height / 2, width, height};
    }

    Read read_;
    bool compact_;
};

// Keep the badge click separate from the row's normal selection and connect gestures.
class IrisProfileCardView final : public QListView {
public:
    explicit IrisProfileCardView(QWidget *parent) : QListView(parent) {
        viewport()->setMouseTracking(true);
    }

    void setCardDelegate(IrisRowCard *delegate, std::function<void(const QModelIndex &)> onBadge) {
        cardDelegate_ = delegate;
        onBadge_ = std::move(onBadge);
        setItemDelegate(delegate);
    }

protected:
    void mousePressEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton) {
            badgeGesture_ = badgeIndexAt(event->position().toPoint(), true);
            if (badgeGesture_.isValid()) {
                badgeDown_ = true;
                event->accept();
                return;
            }
        }
        QListView::mousePressEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton && std::exchange(badgeDown_, false)) {
            const auto released = badgeIndexAt(event->position().toPoint());
            const bool activate = released.isValid() && released == badgeGesture_;
            badgeGesture_ = QPersistentModelIndex();
            event->accept();
            if (activate && onBadge_) onBadge_(released);
            return;
        }
        QListView::mouseReleaseEvent(event);
    }

    void mouseDoubleClickEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton && badgeIndexAt(event->position().toPoint(), true).isValid()) {
            badgeDown_ = true;
            badgeGesture_ = QPersistentModelIndex();
            event->accept();
            return;
        }
        QListView::mouseDoubleClickEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override {
        viewport()->setCursor(badgeIndexAt(event->position().toPoint()).isValid() ? Qt::PointingHandCursor : Qt::ArrowCursor);
        if (badgeDown_) { event->accept(); return; }
        QListView::mouseMoveEvent(event);
    }

private:
    QModelIndex badgeIndexAt(const QPoint &point, bool includeBusy = false) const {
        const auto index = indexAt(point);
        if (!cardDelegate_ || !index.isValid()) return {};
        QStyleOptionViewItem option;
        initViewItemOption(&option);
        option.rect = visualRect(index);
        return cardDelegate_->badgeAt(option, index, point, includeBusy) ? index : QModelIndex();
    }

    IrisRowCard *cardDelegate_ = nullptr;
    std::function<void(const QModelIndex &)> onBadge_;
    QPersistentModelIndex badgeGesture_;
    bool badgeDown_ = false;
};
