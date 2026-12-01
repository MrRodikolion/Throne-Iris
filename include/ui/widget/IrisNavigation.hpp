#pragma once

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QPainter>
#include <QPainterPath>
#include <QToolButton>

class IrisNavigation final : public QWidget {
    class Button final : public QToolButton {
    public:
        Button(int page, const QString &label, QWidget *parent) : QToolButton(parent), page_(page) {
            setText(label);
            setAccessibleName(label);
            setToolTip(label);
            setCheckable(true);
            setCursor(Qt::PointingHandCursor);
            setFocusPolicy(Qt::StrongFocus);
            setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            setFixedHeight(68);
        }

    protected:
        void paintEvent(QPaintEvent *) override {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            const auto colors = palette();
            const bool active = isChecked();
            const bool hover = underMouse();
            const bool pressed = isDown();
            const auto accent = colors.color(QPalette::Link);
            const auto face = active || pressed ? colors.color(QPalette::Highlight)
                                     : hover ? colors.color(QPalette::Button) : colors.color(QPalette::Base);
            const auto ink = active ? accent : colors.color(QPalette::ButtonText);
            const int square = qMax(0, qMin(40, width() - 6));
            const QRectF tile((width() - square) / 2., 4, square, square);
            p.setBrush(face);
            p.setPen(QPen(active || hasFocus() ? accent : colors.color(QPalette::Mid), hasFocus() ? 2 : 1));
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
            const QRect label(3, 47, qMax(0, width() - 6), 20);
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
    };

public:
    explicit IrisNavigation(QWidget *parent) : QWidget(parent), group_(new QButtonGroup(this)), layout_(new QHBoxLayout(this)) {
        setObjectName(QStringLiteral("irisNavigation"));
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setFixedHeight(68);
        setMaximumWidth(610);
        layout_->setContentsMargins(0, 0, 0, 0);
        layout_->setSpacing(2);
    }

    void addPage(const QString &label) {
        const int index = group_->buttons().size();
        auto *button = new Button(index, label, this);
        button->setObjectName(QStringLiteral("irisNavigationPage%1").arg(index));
        group_->addButton(button, index);
        layout_->addWidget(button, 1);
        if (index == 0) button->setChecked(true);
    }

    void setCurrentIndex(int index) {
        if (auto *button = group_->button(index)) button->setChecked(true);
    }

    QButtonGroup *group() const { return group_; }

private:
    QButtonGroup *group_;
    QHBoxLayout *layout_;
};
