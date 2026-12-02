#include "include/ui/utils/IrisFavoriteProfiles.hpp"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <cassert>

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    assert(dir.isValid());
    assert(IrisFavorites::load(dir.path()).isEmpty());
    const QList<int> favorites{11, 7};
    assert(IrisFavorites::save(dir.path(), favorites));
    assert(IrisFavorites::load(dir.path()) == favorites); // fresh QSettings instance
    const auto a = IrisFavorites::compose(favorites, {7, 4, 9, 3}, 2);
    assert((a.ids == QList<int>{11, 7, 4, 9, 3}) && a.favorites == 2 && a.pins == 1);
    const auto b = IrisFavorites::compose(favorites, {6, 11, 1}, 1);
    assert((b.ids == QList<int>{11, 7, 6, 1}) && b.pins == 1);
    const auto sorted = IrisFavorites::compose(favorites, {3, 4, 7, 9}, 0);
    assert((sorted.ids == QList<int>{11, 7, 3, 4, 9}) && sorted.pins == 0);
    assert(IrisFavorites::compose(favorites, {}, 0).ids == favorites);
    assert(IrisFavorites::compose({}, {5, 5, 7}, 0).ids == QList<int>({5, 5, 7})); // preserve legacy group slots
    assert(IrisFavorites::save(dir.path(), {}));
    assert(IrisFavorites::load(dir.path()).isEmpty());
}
