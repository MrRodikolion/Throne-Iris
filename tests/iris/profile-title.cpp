// Standalone Qt Widgets regression test; run with QT_QPA_PLATFORM=offscreen.
#include "include/ui/widget/IrisLinearLayout.hpp"
#include "include/ui/widget/IrisProfileTitle.hpp"

#include <QApplication>
#include <cstdlib>

namespace {
void require(bool condition, const char *why) {
    if (!condition) qFatal("%s", why);
}
}

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    IrisProfileTitle title(QStringLiteral("🇫🇮 Финляндия · Хельсинки 01"));
    title.setFont(QFont(QStringLiteral("Sans"), 15, QFont::DemiBold));
    const int narrowWidth = title.fontMetrics().horizontalAdvance(QStringLiteral("🇫🇮 Финляндия · Хель"));
    const auto narrow = title.linesForWidth(narrowWidth);
    const auto noOrphan = title.linesForWidth(title.fontMetrics().horizontalAdvance(QStringLiteral("🇫🇮 Финляндия · Хельсинки")));
    const auto wide = title.linesForWidth(title.fontMetrics().horizontalAdvance(title.text()) + 10);
    require(narrow.size() == 2 && narrow.join(QLatin1Char(' ')) == title.text(), "normal name wraps without losing text");
    require(noOrphan.size() == 2 && noOrphan.back() == QStringLiteral("Хельсинки 01"), "trailing index stays with the preceding word");
    require(wide == QStringList{title.text()}, "normal name fits one wide line");
    const QSize originalSize = title.sizeHint();

    title.setText(QStringLiteral("服务器🚀é").repeated(80));
    const auto longName = title.linesForWidth(narrowWidth);
    require(longName.size() == 2 && longName.back().contains(QChar(0x2026)), "pathological unbroken name is bounded");
    require(title.sizeHint() == originalSize && title.minimumSizeHint().width() == 0, "name cannot change rail allocation");
    require(title.linesForWidth(0).isEmpty(), "zero-width paint is safe");
    const QString sample = QStringLiteral("🇫🇮👩🏽‍💻é🇯🇵 server");
    QTextBoundaryFinder boundaries(QTextBoundaryFinder::Grapheme, sample);
    for (int width = 0; width <= 300; ++width) {
        auto part = IrisProfileText::elide(sample, title.font(), &title, width);
        if (part.endsWith(QChar(0x2026))) part.chop(1);
        boundaries.setPosition(part.size());
        require(sample.startsWith(part) && boundaries.isAtBoundary(), "elision must preserve whole graphemes");
    }
    return EXIT_SUCCESS;
}
