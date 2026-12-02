// Standalone Qt Widgets test; no sockets or profile connections.
#include "include/ui/widget/IrisRowCard.hpp"

#include <QApplication>
#include <QStandardItemModel>
#include <QTemporaryDir>
#include <cstdlib>

namespace {
void require(bool condition, const char *why) {
    if (!condition) qFatal("%s", why);
}
void settle() {
    for (int i = 0; i < 6; ++i) qApp->processEvents();
}
}

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    using namespace IrisProfileCards;
    const auto host = plainAddress(QStringLiteral("lab.example.test"));
    require(host.text == QStringLiteral("lab.example.test") && !host.literalIp, "DNS name is shown as a host");
    const auto ip = plainAddress(QStringLiteral("[2001:db8::3]"));
    require(ip.text == QStringLiteral("2001:db8::3") && ip.literalIp, "configured IPv6 stays a literal");
    for (const auto &bad : {"https://user:password@example.test/", "user:password@example.test", "name@example.test",
                            "host.test/path?token=value", "host.test:443", "example.test/a"})
        require(plainAddress(QString::fromLatin1(bad)).text.isEmpty(), "secret-carrying address rejected");
    QTemporaryDir dir;
    require(dir.isValid(), "temporary settings folder");
    const QString path = dir.filePath(QStringLiteral("cards.ini"));
    {
        QSettings settings(path, QSettings::IniFormat);
        require(loadMode(settings) == Mode::Compact, "default compact");
        require(saveMode(settings, Mode::Tiles), "store choice");
    }
    {
        QSettings settings(path, QSettings::IniFormat);
        require(loadMode(settings) == Mode::Tiles, "reload selected layout");
    }

    IrisProfileCardView view(nullptr);
    QStandardItemModel model(64, 1);
    view.setModel(&model);
    view.setUniformItemSizes(true);
    view.resize(368, 520);
    int badgeClicks = 0;
    auto *delegate = new IrisRowCard(&view, [](const QModelIndex &) {
        return IrisRowCard::Data{QStringLiteral("🇫🇮👩🏽‍💻日本語🚀é").repeated(30), "Lab", "42 ms", false, true, false,
                                 "IP: 192.0.2.5", "Port: 443", "Trojan", "Group: Fixture", {}};
    }, true);
    view.setCardDelegate(delegate, [&](const QModelIndex &) { ++badgeClicks; });
    view.show(); settle();
    const auto first = model.index(0, 0);
    const auto second = model.index(1, 0);
    const int h = view.visualRect(first).height();
    require(h >= 35 && h < 52, "existing compact row density");
    view.setCurrentIndex(first);
    view.setPresentation(Mode::Detailed); settle();
    require(view.visualRect(first).height() >= h+20 && view.currentIndex() == first, "detailed size and selection");
    view.setPresentation(Mode::Tiles); settle();
    require(view.visualRect(first).x() == view.visualRect(second).x(), "one card per row at narrow size");
    require(view.horizontalScrollBar()->maximum() == 0, "horizontal scrolling never needed");
    view.resize(668, 520); settle();
    require(view.visualRect(first).top() == view.visualRect(second).top()
            && view.visualRect(first).left() < view.visualRect(second).left(), "tiles adapt to wide resize");
    require(view.currentIndex() == first, "resize preserves selection");
    QStyleOptionViewItem option;
    option.initFrom(&view);
    option.rect = view.visualRect(first);
    QPoint hit;
    bool found = false;
    for (int y = option.rect.bottom(); !found && y >= option.rect.top(); --y) {
        for (int x = option.rect.right(); !found && x >= option.rect.left(); --x) {
            if (delegate->badgeAt(option, first, {x,y})) { hit = {x,y}; found = true; }
        }
    }
    require(found, "tile badge has a clickable region");
    auto *vp = view.viewport();
    QMouseEvent press(QEvent::MouseButtonPress, hit, vp->mapToGlobal(hit), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QMouseEvent release(QEvent::MouseButtonRelease, hit, vp->mapToGlobal(hit), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(vp, &press); QApplication::sendEvent(vp, &release);
    require(badgeClicks == 1 && view.currentIndex() == first, "badge action remains separate");
    model.removeRows(0, model.rowCount()); settle();
    require(view.model()->rowCount() == 0 && view.horizontalScrollBar()->maximum() == 0, "empty grid is safe");
    return EXIT_SUCCESS;
}
