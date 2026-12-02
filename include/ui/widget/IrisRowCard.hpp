#pragma once

#include <QCoreApplication>
#include <QHelpEvent>
#include <QListView>
#include <QMouseEvent>
#include <QPainter>
#include <QPersistentModelIndex>
#include <QToolTip>
#include <QStyledItemDelegate>
#include <QScrollBar>
#include <QTextLayout>
#include <QTimer>
#include <functional>
#include <utility>

#include "include/ui/widget/IrisMotion.hpp"
#include "include/ui/widget/IrisProfileCardOptions.hpp"

// One canvas per visible row: the view's existing model still owns identity, selection and actions.
class IrisRowCard final : public QStyledItemDelegate {
public:
    struct Data {
        QString title, detail, badge;
        bool active = false;
        bool badgeAction = false;
        bool badgeBusy = false;
        QString address, port, protocol, group, state;
        bool favorite = false;
    };
    using Mode = IrisProfileCards::Mode;
    using Read = std::function<Data(const QModelIndex &)>;
    IrisRowCard(QObject *parent, Read read, bool compact = false)
        : QStyledItemDelegate(parent), read_(std::move(read)), profile_(compact) {}

    void setPresentation(Mode mode, const QSize &tileCell = {}) { mode_ = mode; tileCell_ = tileCell; }

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &) const override {
        if (profile_ && mode_ == Mode::Tiles) return tileCell_;
        if (profile_ && mode_ == Mode::Detailed) return {160, qMax(64, option.fontMetrics.height() * 3 + 17)};
        return profile_ ? QSize(120, qMax(35, option.fontMetrics.height() * 2 + 7))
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
        if (profile_ && event && view && index.isValid() && event->type() == QEvent::ToolTip) {
            const auto row = read_(index);
            QStringList tooltip{row.title.toHtmlEscaped()};
            for (const auto &field : {row.detail, row.address, row.port, row.protocol, row.group, row.state})
                if (!field.isEmpty()) tooltip << field.toHtmlEscaped();
            QToolTip::showText(event->globalPos(), tooltip.join(QStringLiteral("<br>")), view->viewport());
            return true;
        }
        return QStyledItemDelegate::helpEvent(event, view, option, index);
    }

    void setMotion(const QPersistentModelIndex &oldHover, const QPersistentModelIndex &hover,
                   const QPersistentModelIndex &press, qreal progress) {
        oldHover_ = oldHover;
        hover_ = hover;
        press_ = press;
        motionProgress_ = progress;
    }

    void paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &index) const override {
        const auto data = read_(index);
        const bool selected = o.state.testFlag(QStyle::State_Selected);
        const bool focused = o.state.testFlag(QStyle::State_HasFocus);
        const auto box = surface(o.rect);
        if (box.width() <= 24) return;
        p->save();
        p->setClipRect(o.rect);
        p->setRenderHint(QPainter::Antialiasing);
        const auto accent = o.palette.color(QPalette::Link);
        const auto normal = data.favorite ? IrisMotion::mix(o.palette.window().color(), accent, .09) : o.palette.window().color();
        const auto base = (selected || data.active) ? o.palette.highlight().color() : normal;
        const qreal hover = profile_ ? (index == hover_ ? motionProgress_ : index == oldHover_ ? 1. - motionProgress_ : 0.)
                                     : o.state.testFlag(QStyle::State_MouseOver) ? 1. : 0.;
        const bool pressed = profile_ && index == press_;
        const auto hoverFill = selected || data.active ? base : IrisMotion::mix(base, o.palette.button().color(), hover);
        const auto fill = pressed ? IrisMotion::mix(hoverFill, accent, .14) : hoverFill;
        const auto outline = focused || data.active || data.favorite ? accent : o.palette.mid().color();
        const bool moreDetail = profile_ && mode_ != Mode::Compact;
        if (selected || data.active || focused || pressed || hover > 0. || moreDetail || data.favorite) {
            p->setPen(focused || moreDetail || data.favorite ? QPen(outline, focused ? 1.5 : .8) : QPen(Qt::NoPen));
            p->setBrush(fill);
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
        if (moreDetail) {
            if (mode_ == Mode::Tiles) paintTile(p, o, box, data, fill, foreground, accent, badge, strong);
            else paintDetails(p, o, box, data, fill, foreground, badge, strong);
        } else {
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
        }
        p->setFont(o.font);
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

    QRect surface(const QRect &rect) const {
        if (profile_ && mode_ == Mode::Tiles) {
            const int side = qMin(rect.height(), rect.width()) - 8;
            return {rect.left() + (rect.width() - side) / 2, rect.top() + 4, side, side};
        }
        const int margin = profile_ && mode_ == Mode::Compact ? 1 : 3;
        return rect.adjusted(3, margin, -3, -margin);
    }

    static void field(QPainter *p, const QRect &row, const QString &value) {
        if (!value.isEmpty() && row.width() > 0)
            p->drawText(row, Qt::AlignVCenter | Qt::TextSingleLine,
                        p->fontMetrics().elidedText(value, Qt::ElideRight, row.width()));
    }

    static void paintDetails(QPainter *p, const QStyleOptionViewItem &o, const QRect &box, const Data &data,
                             const QColor &fill, const QColor &ink, const QRect &badge, const QFont &strong) {
        const int left = box.left() + 12;
        const int w = box.width() - 24 - badge.width();
        const int line = o.fontMetrics.height() + 2;
        int y = box.center().y() - 3 * line / 2;
        p->setFont(strong);
        field(p, {left, y, w, line}, data.title);
        p->setFont(o.font);
        p->setPen(muted(ink, fill));
        QStringList endpoint;
        for (const auto &part : {data.protocol, data.address, data.port}) if (!part.isEmpty()) endpoint << part;
        field(p, {left, y += line, w, line}, endpoint.join(QStringLiteral("  ·  ")));
        QStringList labels;
        for (const auto &part : {data.group, data.state}) if (!part.isEmpty()) labels << part;
        field(p, {left, y + line, w, line}, labels.join(QStringLiteral("  ·  ")));
    }

    static void paintTile(QPainter *p, const QStyleOptionViewItem &o, const QRect &box, const Data &data,
                          const QColor &fill, const QColor &ink, const QColor &accent, const QRect &badge,
                          const QFont &bold) {
        const auto inside = box.adjusted(14, 11, -14, -11);
        const int w = inside.width();
        const int line = o.fontMetrics.height() + 3;
        int y = inside.top();
        p->setFont(o.font);
        p->setPen(data.active ? accent : muted(ink, fill));
        field(p, {inside.left(), y, w, line}, data.state.isEmpty() ? data.protocol : data.state);
        y += line + 7;
        auto heading = bold;
        if (heading.pointSizeF() > 0) heading.setPointSizeF(heading.pointSizeF() * 1.12);
        p->setFont(heading);
        p->setPen(ink);
        const auto title = data.title.simplified();
        QTextLayout titleLayout(title, heading, p->device());
        QTextOption option;
        option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        titleLayout.setTextOption(option);
        titleLayout.beginLayout();
        for (int i = 0; i < 2; ++i) {
            auto span = titleLayout.createLine();
            if (!span.isValid()) break;
            span.setLineWidth(qMax(1, w));
            const auto start = span.textStart();
            const auto count = span.textLength();
            field(p, {inside.left(), y, w, line + 2},
                  i == 1 ? title.mid(start) : title.mid(start, count).trimmed());
            y += line + 2;
        }
        titleLayout.endLayout();
        p->setFont(o.font);
        p->setPen(muted(ink, fill));
        y = qMax(y + 5, inside.center().y() - line);
        for (const auto &text : {data.group, data.address, data.port}) {
            if (!text.isEmpty() && y + line < inside.bottom() - line) {
                field(p, {inside.left(), y, w, line}, text);
                y += line;
            }
        }
        if (!data.state.isEmpty())
            field(p, {inside.left(), inside.bottom() - line, w - badge.width() - 6, line}, data.protocol);
    }

    QRect badgeRect(const QStyleOptionViewItem &option, const QString &text) const {
        if (text.isEmpty()) return {};
        const auto box = mode_ == Mode::Tiles && profile_ ? surface(option.rect).adjusted(7, 7, -7, -7)
                                                         : option.rect.adjusted(4, 3, -4, -3);
        auto strong = option.font;
        strong.setBold(true);
        const int width = qMin(box.width() / 3, QFontMetrics(strong).horizontalAdvance(profile_ ? QStringLiteral("9999 ms") : text) + (profile_ ? 12 : 20));
        const int height = qMin(box.height() - 4, option.fontMetrics.height() + 8);
        if (width < 24 || height <= 0) return {};
        const int top = mode_ == Mode::Tiles && profile_ ? box.bottom() - height - 2 : box.center().y() - height / 2;
        return {box.right() - 9 - width, top, width, height};
    }

    Read read_;
    bool profile_;
    Mode mode_ = Mode::Compact;
    QSize tileCell_;
    QPersistentModelIndex oldHover_;
    QPersistentModelIndex hover_;
    QPersistentModelIndex press_;
    qreal motionProgress_ = 0.;
};

// Keep the badge click separate from the row's normal selection and connect gestures.
class IrisProfileCardView final : public QListView {
public:
    explicit IrisProfileCardView(QWidget *parent)
        : QListView(parent), hoverProgress_(this, [this] { repaintMotion(); }) {
        viewport()->setMouseTracking(true);
    }

    using Mode = IrisProfileCards::Mode;
    Mode presentation() const { return mode_; }

    void setPresentation(Mode mode) {
        if (mode_ == mode) return;
        mode_ = mode;
        const QPersistentModelIndex current(currentIndex());
        const bool tiles = mode == Mode::Tiles;
        setViewMode(tiles ? QListView::IconMode : QListView::ListMode);
        setMovement(QListView::Static);
        setFlow(tiles ? QListView::LeftToRight : QListView::TopToBottom);
        setWrapping(tiles);
        setGridSize(QSize());
        setResizeMode(tiles ? QListView::Adjust : QListView::Fixed);
        setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        recalculatePresentation();
        scheduleDelayedItemsLayout();
        if (current.isValid()) QTimer::singleShot(0, this, [this, current] { if (current.isValid()) scrollTo(current); });
    }

    void setCardDelegate(IrisRowCard *delegate, std::function<void(const QModelIndex &)> onBadge) {
        cardDelegate_ = delegate;
        onBadge_ = std::move(onBadge);
        setItemDelegate(delegate);
    }

protected:
    bool viewportEvent(QEvent *event) override {
        if (event->type() == QEvent::Leave) setHover(QModelIndex{});
        if (event->type() == QEvent::Resize && mode_ == Mode::Tiles && !gridUpdateQueued_) {
            gridUpdateQueued_ = true;
            QTimer::singleShot(0, this, [this] {
                gridUpdateQueued_ = false;
                if (mode_ == Mode::Tiles) recalculatePresentation();
            });
        }
        return QListView::viewportEvent(event);
    }

    void mousePressEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton) {
            press_ = indexAt(event->position().toPoint());
            repaintMotion();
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
        if (event->button() == Qt::LeftButton) {
            const auto repaint = visualRect(press_);
            press_ = QPersistentModelIndex{};
            repaintMotion();
            if (!repaint.isEmpty()) viewport()->update(repaint);
        }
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
        setHover(indexAt(event->position().toPoint()));
        viewport()->setCursor(badgeIndexAt(event->position().toPoint()).isValid() ? Qt::PointingHandCursor : Qt::ArrowCursor);
        if (badgeDown_) { event->accept(); return; }
        QListView::mouseMoveEvent(event);
    }

private:
    void recalculatePresentation() {
        if (!cardDelegate_) return;
        if (mode_ == Mode::Tiles) {
            // Reserve the vertical bar even while empty so its visibility cannot add/remove a column.
            const int width = contentsRect().width() - verticalScrollBar()->sizeHint().width() - 1;
            const auto metrics = IrisProfileCards::grid(width, qMax(205, fontMetrics().height() * 11));
            cardDelegate_->setPresentation(mode_, metrics.cell);
            if (gridSize() != metrics.cell) setGridSize(metrics.cell);
        } else {
            cardDelegate_->setPresentation(mode_);
        }
        viewport()->update();
    }

    void setHover(const QModelIndex &index) {
        if (hover_ == index) return;
        const auto stale = visualRect(oldHover_);
        oldHover_ = hover_;
        hover_ = index;
        hoverProgress_.jump(0.);
        hoverProgress_.to(1., 115);
        if (!stale.isEmpty()) viewport()->update(stale);
    }

    void repaintMotion() {
        if (!cardDelegate_) return;
        cardDelegate_->setMotion(oldHover_, hover_, press_, hoverProgress_.value());
        // Only the few touched rows repaint; model size and scroll positions are not animated.
        for (const auto &index : {oldHover_, hover_, press_}) {
            const auto area = visualRect(index);
            if (!area.isEmpty()) viewport()->update(area);
        }
    }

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
    Mode mode_ = Mode::Compact;
    bool gridUpdateQueued_ = false;
    QPersistentModelIndex oldHover_;
    QPersistentModelIndex hover_;
    QPersistentModelIndex press_;
    IrisMotion::Progress hoverProgress_;
};
