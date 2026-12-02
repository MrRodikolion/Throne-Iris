#pragma once

#include <QButtonGroup>
#include <QVBoxLayout>
#include <QPainter>
#include <QPainterPath>
#include <QToolButton>

#include "include/ui/widget/IrisMotion.hpp"

class IrisNavigation final : public QWidget {
    class Button final : public QToolButton {
    public:
        Button(int page, const QString &label, QWidget *parent)
            : QToolButton(parent), page_(page), hover_(this, [this] { update(); }),
              press_(this, [this] { update(); }) {
            setText(label);
            setAccessibleName(label);
            setToolTip(label);
            setCheckable(true);
            setCursor(Qt::PointingHandCursor);
            setFocusPolicy(Qt::StrongFocus);
            setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            setFixedHeight(57);
            connect(this, &QAbstractButton::pressed, this, [this] { press_.to(1., 80); });
            connect(this, &QAbstractButton::released, this, [this] { press_.to(0., 120); });
        }

    protected:
        void enterEvent(QEnterEvent *event) override { hover_.to(1.); QToolButton::enterEvent(event); }
        void leaveEvent(QEvent *event) override { hover_.to(0.); QToolButton::leaveEvent(event); }

        void paintEvent(QPaintEvent *) override {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            const auto colors = palette();
            const bool active = isChecked();
            const auto accent = colors.color(QPalette::Link);
            const auto idle = IrisMotion::mix(colors.color(QPalette::Window), colors.color(QPalette::Button), hover_.value());
            const auto face = active ? colors.color(QPalette::Highlight)
                                     : IrisMotion::mix(idle, colors.color(QPalette::Highlight), press_.value());
            const auto ink = active ? accent : colors.color(QPalette::ButtonText);
            const int square = qMax(0, qMin(34, width() - 6));
            const qreal inset = press_.value() * 1.2;
            const QRectF tile = QRectF((width() - square) / 2., 4, square, square).adjusted(inset, inset, -inset, -inset);
            p.setBrush(face);
            p.setPen(hasFocus() ? QPen(accent, 1.5) : QPen(Qt::NoPen));
            p.drawRoundedRect(tile, 8, 8);
            if (square >= 24) {
                p.save();
                p.translate(tile.center() - QPointF(12, 12));
                p.setPen(QPen(ink, 1.65, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                p.setBrush(Qt::NoBrush);
                drawGlyph(p, page_);
                p.restore();
            }

            auto captionFont = font();
            captionFont.setBold(active);
            p.setFont(captionFont);
            p.setPen(active ? accent : colors.color(QPalette::WindowText));
            const QRect label(3, 38, qMax(0, width() - 6), 19);
            p.drawText(label, Qt::AlignCenter, p.fontMetrics().elidedText(text(), Qt::ElideRight, label.width()));
        }

    private:
        static void drawGlyph(QPainter &p, int page) {
            switch (page) {
            case 0: // Home
                p.drawPolyline(QPolygonF{{3, 11}, {12, 3}, {21, 11}});
                p.drawPolyline(QPolygonF{{5, 10}, {5, 20}, {10, 20}, {10, 14}, {14, 14}, {14, 20}, {19, 20}, {19, 10}});
                break;
            case 1: // Subscriptions
                p.drawRoundedRect(QRectF(6, 4, 14, 13), 2, 2);
                p.drawPolyline(QPolygonF{{3, 8}, {3, 20}, {16, 20}});
                p.drawLine(QPointF(9, 8), QPointF(17, 8));
                p.drawLine(QPointF(9, 12), QPointF(15, 12));
                break;
            case 2: // Settings
                for (int i = 0; i < 3; ++i) {
                    const int y = 6 + i * 6;
                    const int x = i == 1 ? 16 : 8;
                    p.drawLine(QPointF(3, y), QPointF(x - 2, y));
                    p.drawLine(QPointF(x + 2, y), QPointF(21, y));
                    p.drawEllipse(QPointF(x, y), 2, 2);
                }
                break;
            case 3: // Iris
                p.drawPolygon(QPolygonF{{12, 3}, {14.5, 9.5}, {21, 12}, {14.5, 14.5},
                    {12, 21}, {9.5, 14.5}, {3, 12}, {9.5, 9.5}});
                break;
            case 4: { // Server routes
                QPainterPath trail(QPointF(6, 17));
                trail.lineTo(6, 9);
                trail.quadTo(6, 6, 9, 6);
                trail.lineTo(17, 6);
                p.drawPath(trail);
                p.drawPolyline(QPolygonF{{15, 3}, {18, 6}, {15, 9}});
                p.drawEllipse(QPointF(6, 19), 2, 2);
                p.drawLine(QPointF(11, 15), QPointF(20, 15));
                p.drawPolyline(QPolygonF{{17, 12}, {20, 15}, {17, 18}});
                break;
            }
            }
        }

        int page_;
        IrisMotion::Progress hover_;
        IrisMotion::Progress press_;
    };

public:
    explicit IrisNavigation(QWidget *parent) : QWidget(parent), group_(new QButtonGroup(this)), layout_(new QVBoxLayout(this)) {
        setObjectName(QStringLiteral("irisNavigation"));
        setFixedWidth(74);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
        layout_->setContentsMargins(0, 0, 0, 0);
        layout_->setSpacing(2);
    }

    void addGap() { layout_->addStretch(1); }

    void addPage(int index, const QString &label) {
        auto *button = new Button(index, label, this);
        button->setObjectName(QStringLiteral("irisNavigationPage%1").arg(index));
        group_->addButton(button, index);
        layout_->addWidget(button);
        if (lastButton_) QWidget::setTabOrder(lastButton_, button);
        lastButton_ = button;
        if (index == 0) button->setChecked(true);
    }

    void setCurrentIndex(int index) {
        if (auto *button = group_->button(index)) button->setChecked(true);
    }

    QButtonGroup *group() const { return group_; }

private:
    QButtonGroup *group_;
    QVBoxLayout *layout_;
    QToolButton *lastButton_ = nullptr;
};
