#pragma once

#include <QSplitter>

// Reapply only the user's preferred ratio on resize. Qt's splitter enforces
// the children's minimum heights; a short window must not redefine the preference.
class IrisMonitorSplitter final : public QSplitter {
public:
    explicit IrisMonitorSplitter(int percent, QWidget *parent = nullptr)
        : QSplitter(Qt::Vertical, parent), preferred_(qBound(1, percent, 99)) {
        setObjectName(QStringLiteral("irisMonitorSplitter"));
        setChildrenCollapsible(false);
        setHandleWidth(8);
        connect(this, &QSplitter::splitterMoved, this, [this] {
            const auto s = sizes();
            if (s.size() == 2 && s[0] > 0 && s[1] > 0)
                preferred_ = qBound(1, qRound(100.0 * s[0] / (s[0] + s[1])), 99);
        });
    }
    int preferredPercent() const { return preferred_; }
    void applyPreference() {
        if (count() != 2 || widget(0)->isHidden() || widget(1)->isHidden()) return;
        const int available = height() - handleWidth();
        if (available < 1) return;
        const int top = qRound(available * preferred_ / 100.0);
        setSizes({top, available - top});
    }
protected:
    void resizeEvent(QResizeEvent *e) override { QSplitter::resizeEvent(e); applyPreference(); }
    void showEvent(QShowEvent *e) override { QSplitter::showEvent(e); applyPreference(); }
private:
    int preferred_;
};
