// Build from the project root using a system Qt 6 development installation:
// c++ -std=c++20 -I. script/ci/iris_desktop_smoke.cpp src/database/SettingsSchema.cpp \
//     $(pkg-config --cflags --libs Qt6Widgets Qt6Test) -o /tmp/iris-desktop-smoke
// QT_QPA_PLATFORM=offscreen /tmp/iris-desktop-smoke
// No core, network, local profiles or administrator permissions are needed.
#include "include/ui/widget/IrisNavigation.hpp"
#include "include/ui/widget/IrisAppCatalog.hpp"
#include "include/ui/widget/IrisRowCard.hpp"
#include "include/ui/widget/IrisUrlTestPanel.hpp"
#include "include/ui/app/IrisReleaseCheck.hpp"
#include "include/database/SettingsSchema.h"
#include <QApplication>
#include <QTest>
#include <QTableView>
#include <QTreeView>
#include <QStandardItemModel>
#include <QAbstractItemView>
#include <QItemSelectionModel>
#include <QHeaderView>
#include <cassert>
#include <cstdio>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    const IrisAppCatalog::App telegram{QStringLiteral("Telegram Desktop"), QStringLiteral("/apps/Telegram.exe")};
    assert(IrisAppCatalog::matches(telegram, QStringLiteral("  TELEGRAM desktop ")));
    assert(IrisAppCatalog::matches(telegram, QStringLiteral("telegram.exe")));
    assert(!IrisAppCatalog::matches(telegram, QStringLiteral("telegram browser")));
    assert(IrisAppCatalog::pathKey(QStringLiteral(" /apps/../apps/Telegram.exe ")) ==
           IrisAppCatalog::pathKey(telegram.executable));

    IrisNavigation navigation(nullptr);
    for (const auto &label : {QString("Home"), QString("Subscriptions"), QString("Settings"),
                              QString("Iris"), QString("Server routes")})
        navigation.addPage(label);
    assert(navigation.group()->checkedId() == 0);
    navigation.show();
    for (int height : {360, 580, 780}) {
        navigation.resize(94, height);
        assert(navigation.width() == 94);
        app.processEvents();
        QRect last;
        for (int i = 0; i < 5; ++i) {
            auto *button = navigation.group()->button(i);
            assert(button && button->isVisible() && navigation.rect().contains(button->geometry()));
            assert(!last.intersects(button->geometry()));
            assert(last.isNull() || last.top() < button->geometry().top());
            last = button->geometry();
            QTest::mouseClick(button, Qt::LeftButton);
            assert(navigation.group()->checkedId() == i);
        }
        navigation.setCurrentIndex(0);
        assert(navigation.group()->checkedId() == 0);
    }

    QStandardItemModel data(0, 3);
    for(int i=0;i<50;i++) data.appendRow({new QStandardItem("SOCKS5"), new QStandardItem("localhost"), new QStandardItem(QString("Profile %1").arg(i))});
    QTableView table;
    table.setModel(&data);
    IrisProfileCardView cards(nullptr);
    cards.setModel(&data);
    cards.setModelColumn(2);
    cards.setSelectionModel(table.selectionModel());
    cards.setSelectionMode(QAbstractItemView::ExtendedSelection);
    cards.setSelectionBehavior(QAbstractItemView::SelectRows);
    cards.setUniformItemSizes(true);
    cards.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    bool busy = false;
    QList<int> retested;
    int doubleClicks = 0;
    cards.setCardDelegate(new IrisRowCard(&cards, [&busy](const QModelIndex& i) {
        return IrisRowCard::Data{i.data().toString(), i.siblingAtColumn(0).data().toString(),
                                "28 ms", false, i.row() != 2 && !busy, i.row() == 1 && busy};
    }), [&retested, &busy](const QModelIndex &i) { retested << i.row(); busy = true; });
    QObject::connect(&cards, &QListView::doubleClicked, &cards, [&doubleClicks] { ++doubleClicks; });
    cards.resize(470, 375);
    cards.show();
    app.processEvents();
    auto index = data.index(1, 2);
    const auto cardRect = cards.visualRect(index);
    assert(cardRect.width() >= 400);
    assert(cardRect.height() >= 52);
    assert(cards.indexAt(cardRect.center()) == index);
    table.selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    assert(table.selectionModel()->selectedRows(0).value(0) == data.index(1, 0));

    auto click = [&](const QPoint &p) { QTest::mouseClick(cards.viewport(), Qt::LeftButton, Qt::NoModifier, p); };
    const auto badgeCenter = [](const QRect &row) { return QPoint(row.right() - 25, row.center().y()); };
    const QPoint target = badgeCenter(cardRect);
    const auto selected = data.index(0, 2);
    table.selectionModel()->setCurrentIndex(selected, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    QTest::mousePress(cards.viewport(), Qt::LeftButton, Qt::NoModifier, target);
    QTest::mouseRelease(cards.viewport(), Qt::LeftButton, Qt::NoModifier, cardRect.center());
    assert(retested.isEmpty() && table.selectionModel()->currentIndex() == selected);
    click(target);
    assert(retested == QList<int>{1} && table.selectionModel()->currentIndex() == selected);
    click(target);
    QTest::mouseDClick(cards.viewport(), Qt::LeftButton, Qt::NoModifier, target);
    QTest::mouseRelease(cards.viewport(), Qt::LeftButton, Qt::NoModifier, target);
    assert(retested.size() == 1 && doubleClicks == 0);
    busy = false;
    click(badgeCenter(cards.visualRect(data.index(2, 2))));
    assert(retested.size() == 1);
    click(cardRect.center());
    assert(table.selectionModel()->currentIndex() == index);
    QTest::mouseDClick(cards.viewport(), Qt::LeftButton, Qt::NoModifier, cardRect.center());
    QTest::mouseRelease(cards.viewport(), Qt::LeftButton, Qt::NoModifier, cardRect.center());
    assert(retested.size() == 1 && doubleClicks == 1);


    QStandardItemModel model(0, 2);
    auto *process = new QStandardItem("Browser");
    process->appendRow({new QStandardItem("localhost"), new QStandardItem("TCP")});
    model.appendRow({process,new QStandardItem("100 B")});
    QTreeView tree;
    tree.setModel(&model);
    tree.setHeaderHidden(true);
    tree.setItemDelegate(new IrisRowCard(&tree, [](const QModelIndex& i) { return IrisRowCard::Data{i.data().toString(), {}, "100 B", false}; }));
    tree.resize(470,320);
    tree.setFirstColumnSpanned(0, {}, true);
    tree.setFirstColumnSpanned(0, model.index(0,0), true);
    tree.expandAll();
    tree.show();
    app.processEvents();
    assert(tree.visualRect(model.index(0,0)).width() >= 400);
    assert(tree.visualRect(model.index(0,0, model.index(0,0))).width() >= 380);
    tree.setFirstColumnSpanned(0, {}, false);
    assert(!tree.isFirstColumnSpanned(0, {}));
    namespace schema = Configs::SettingsSchema;
    Configs::SettingsValues defaults;
    Configs::SettingsValues changed;
    for (const auto name : {QStringLiteral("iris_auto_tun"), QStringLiteral("iris_show_connections"),
                            QStringLiteral("iris_show_traffic"), QStringLiteral("iris_include_prereleases")}) {
        const auto *key = schema::Find(name);
        assert(key && key->scope == schema::Scope::Host && key->effects == schema::NoEffect);
        assert(schema::Serialize(defaults, *key) == "true");
        schema::Parse(changed, *key, QStringLiteral("false"));
        assert(schema::Serialize(changed, *key) == "false" && schema::Diff(defaults, changed).contains(name));
    }
    const auto result = IrisUrlTest::summarize({7, 3, 4, 6, 8, 9}, {{3, 52}, {4, 31}, {6, -1}, {8, -2}, {9, 31}}, -2);
    assert(result.working == 3 && result.failed == 1 && result.connectOnly == 1 && result.pending == 1);
    assert(result.bestId == 4 && result.bestMs == 31 && result.bins[0] == 2 && result.bins[1] == 1 && result.bins.back() == 1);
    IrisUrlTest::Panel panel(-2);
    panel.setContext(1, true);
    const auto first = panel.begin(1, {2, 3});
    panel.accept(first, 2, "First", 40);
    panel.accept(first, 3, "Faster", 20);
    panel.accept(first, 3, "Duplicate", 200);
    assert(panel.running() && !panel.best->isEnabled());
    panel.finish(first);
    assert(panel.bestId() == 3 && panel.best->isEnabled());
    panel.setContext(4, true);
    assert(!panel.best->isEnabled());
    const auto next = panel.begin(4, {3});
    panel.accept(first, 3, "Stale", 2);
    assert(panel.bestId() == -1 && panel.running());
    panel.accept(next, 3, "New", -2);
    panel.finish(next);
    assert(panel.bestId() == -1 && !panel.best->isEnabled());
    panel.show();
    app.processEvents();
    auto *collapse = panel.findChild<QToolButton *>("irisUrlCollapse");
    auto openHeight = panel.minimumSizeHint().height();
    collapse->click();
    assert(panel.minimumSizeHint().height() < openHeight);
    using namespace IrisReleaseCheck;
    assert(classifyFailure(403, "0", {}, {}) == Failure::RateLimited);
    assert(classifyFailure(403, "17", "60", {}) == Failure::RateLimited);
    assert(classifyFailure(403, {}, {}, "You have exceeded a secondary rate limit.") == Failure::RateLimited);
    assert(classifyFailure(429, {}, {}, {}) == Failure::RateLimited);
    assert(classifyFailure(403, "17", {}, "Forbidden") == Failure::Forbidden);
    assert(classifyFailure(500, {}, {}, {}) == Failure::Unavailable);
    assert(classifyFailure(0, {}, {}, {}) == Failure::Unavailable);
    const auto current = parse("1.4.5-iris.2");
    assert(current && parse("1.4.5-iris.10") > current && parse("1.4.5-iris.2-beta.5") < current);
    assert(parse("1.4.6-beta.1") > current && parse("1.4.6-rc.1") > parse("1.4.6-beta.9"));
    assert(!parse("1.4.6-iris.99999999999999") && !parse("../1.4.6"));
    const auto makeRelease = [](const QString &tag, const QString &suffix, bool pre, bool draft = false, bool foreign = false) {
        const auto name = QStringLiteral("Throne-Iris-") + tag + suffix;
        const auto host = foreign ? QStringLiteral("https://github.com/throneproj/Throne/releases") : web;
        return QJsonObject{{"tag_name", tag}, {"draft", draft}, {"prerelease", pre}, {"body", "notes"},
            {"assets", QJsonArray{QJsonObject{{"name", name}, {"state", "uploaded"}, {"size", 10},
                {"browser_download_url", host + "/download/" + tag + "/" + name}}}}};
    };
    QStringList windows{QStringLiteral("-Windows-Setup.exe")};
    const QJsonArray releases{
        makeRelease("1.4.5-iris.3", windows.first(), false),
        makeRelease("1.6.0-beta.1", "-linux-x86_64-debian13.tar.gz", true),
        makeRelease("1.7.0", windows.first(), false, true),
        makeRelease("1.8.0", windows.first(), false, false, true),
        makeRelease("1.4.6-beta.1", windows.first(), true),
        makeRelease("1.4.5-iris.10", windows.first(), true),
        makeRelease("1.4.5-iris.1", windows.first(), true)};
    assert(select(releases, *current, true, windows)->tag == "1.4.6-beta.1");
    assert(select(releases, *current, false, windows)->tag == "1.4.5-iris.3");
    assert(!select(releases, *parse("1.4.6"), true, windows));
    std::puts("Iris update selection: versions, prereleases, architecture, drafts and trusted asset URLs passed");
    std::puts("Iris URL test summary, stale/duplicate protection, group safety and collapse passed");
    std::puts("Iris cards, shared selection, expandable rows and settings round-trip passed");
}
