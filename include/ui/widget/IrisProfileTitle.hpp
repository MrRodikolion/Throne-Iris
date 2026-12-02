#pragma once

#include <QLabel>
#include <QPainter>
#include <QStyle>
#include <QStyleOption>
#include "IrisProfileText.hpp"

#include <algorithm>

// The connection card reserves two font-sized lines. Neither the selected
// name nor a refresh may expand the rail or move the connection control.
class IrisProfileTitle final : public QLabel {
public:
    explicit IrisProfileTitle(const QString &name, QWidget *parent = nullptr) : QLabel(name, parent) {
        setTextFormat(Qt::PlainText);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    }

    QSize sizeHint() const override { return {0, lineHeight() * 2}; }
    QSize minimumSizeHint() const override { return sizeHint(); }

    QStringList linesForWidth(int width) const {
        if (width <= 0 || text().isEmpty()) return {};
        QString forLayout = text();
        // Keep a short numeric profile suffix with its preceding word: the
        // second line should not consist of only an index such as "01".
        const auto lastSpace = forLayout.lastIndexOf(QLatin1Char(' '));
        const auto suffix = QStringView(forLayout).mid(lastSpace + 1);
        if (lastSpace > 0 && !suffix.isEmpty() && suffix.size() <= 3
            && std::all_of(suffix.begin(), suffix.end(), [](QChar c) { return c.isDigit(); })) {
            forLayout[lastSpace] = QChar::Nbsp;
        }
        QTextLayout layout(forLayout, font(), this);
        QTextOption options;
        options.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        layout.setTextOption(options);
        QStringList lines;
        layout.beginLayout();
        for (int i = 0; i < 2; ++i) {
            auto line = layout.createLine();
            if (!line.isValid()) break;
            line.setLineWidth(width);
            const qsizetype start = line.textStart();
            const qsizetype end = start + line.textLength();
            lines << (i == 1 && end < text().size()
                          ? IrisProfileText::elide(text().mid(start), font(), this, width)
                          : text().sliced(start, line.textLength()).trimmed());
        }
        layout.endLayout();
        return lines;
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        QStyleOption styleOption;
        styleOption.initFrom(this);
        QRect row = contentsRect();
        painter.setClipRect(row);
        row.setHeight(lineHeight());
        painter.setPen(styleOption.palette.color(isEnabled() ? QPalette::Active : QPalette::Disabled, foregroundRole()));
        for (const auto &line : linesForWidth(row.width())) {
            IrisProfileText::paint(&painter, row, line);
            row.translate(0, row.height());
        }
    }

private:
    int lineHeight() const { return fontMetrics().lineSpacing() + 2; }
};
