#pragma once

#include "include/global/Utils.hpp"
#include "include/ui/widget/IrisAppCatalog.hpp"
#include "include/ui/setting/ProcessPicker.h"
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

class IrisAppPicker final : public QWidget {
public:
    explicit IrisAppPicker(const QStringList &selected, QWidget *parent = nullptr,
                           std::function<QList<IrisAppCatalog::App>()> load = IrisAppCatalog::scan)
        : QWidget(parent), search_(new QLineEdit(this)), list_(new QListWidget(this)),
          status_(new QLabel(this)), paths_(new QPlainTextEdit(this)) {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        search_->setObjectName(QStringLiteral("irisAppSearch"));
        search_->setPlaceholderText(tr("Search apps by name or executable"));
        search_->setClearButtonEnabled(true);
        list_->setObjectName(QStringLiteral("irisInstalledApps"));
        list_->setAccessibleName(tr("Installed applications"));
        list_->setMinimumHeight(112);
        list_->setMaximumHeight(170);
        layout->addWidget(search_);
        layout->addWidget(list_);
        status_->setObjectName(QStringLiteral("irisSectionHint"));
        status_->setWordWrap(true);
        layout->addWidget(status_);
        auto *buttons = new QHBoxLayout;
        auto *browse = new QPushButton(tr("Choose executable…"), this);
        auto *running = new QPushButton(tr("Running and recent apps…"), this);
        browse->setAutoDefault(false);
        running->setAutoDefault(false);
        buttons->addWidget(browse);
        buttons->addWidget(running);
        buttons->addStretch();
        layout->addLayout(buttons);
        paths_->setObjectName(QStringLiteral("irisAppPaths"));
        paths_->setAccessibleName(tr("Selected executable names and paths"));
        paths_->setMaximumHeight(62);
        paths_->setPlaceholderText(tr("Selected applications or paths, one per line"));
        paths_->setPlainText(selected.join('\n'));
        layout->addWidget(paths_);

        connect(search_, &QLineEdit::textChanged, this, [this] { filter(); });
        connect(paths_, &QPlainTextEdit::textChanged, this, [this] { syncChecks(); });
        connect(list_, &QListWidget::itemChanged, this, [this](QListWidgetItem *item) {
            const auto path = item->data(Qt::UserRole).toString();
            auto selected = values();
            const auto key = IrisAppCatalog::pathKey(path);
            selected.removeIf([&key](const QString &p) { return IrisAppCatalog::pathKey(p) == key; });
            if (item->checkState() == Qt::Checked) selected.append(path);
            paths_->setPlainText(selected.join('\n'));
        });
        connect(browse, &QPushButton::clicked, this, [this] {
#ifdef Q_OS_WIN
            const auto filters = tr("Windows executables (*.exe);;All files (*)");
#else
            const QString filters;
#endif
            const auto path = QFileDialog::getOpenFileName(this, tr("Choose executable"), {}, filters);
            if (!path.isEmpty()) append({QDir::toNativeSeparators(path)});
        });
        connect(running, &QPushButton::clicked, this, [this] {
            append(ProcessPicker::Pick(this, {ProcessPicker::Match::Path, ProcessPicker::Match::Name}));
        });

        status_->setText(tr("Looking for installed apps…"));
        const QPointer<IrisAppPicker> self(this);
        runOnNewThread([self, load = std::move(load)] {
            const auto apps = load();
            runOnUiThread([self, apps] { if (self) self->populate(apps); });
        });
    }

    QStringList values() const {
        QStringList out;
        for (auto item : paths_->toPlainText().split('\n')) {
            item = item.trimmed();
            if (!item.isEmpty()) out.append(item);
        }
        return out;
    }

private:
    void populate(const QList<IrisAppCatalog::App> &apps) {
        const QSignalBlocker block(list_);
        list_->clear();
        for (const auto &app : apps) {
            auto *item = new QListWidgetItem(app.name + QStringLiteral("  ·  ") + QFileInfo(app.executable).fileName(), list_);
            item->setData(Qt::UserRole, app.executable);
            item->setData(Qt::UserRole + 1, app.name);
            item->setToolTip(app.executable);
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            item->setCheckState(Qt::Unchecked);
        }
        loaded_ = true;
        syncChecks();
        filter();
    }
    void syncChecks() {
        const QSignalBlocker block(list_);
        QSet<QString> selected;
        for (const auto &path : values()) selected.insert(IrisAppCatalog::pathKey(path));
        for (int i = 0; i < list_->count(); ++i) {
            auto *item = list_->item(i);
            item->setCheckState(selected.contains(IrisAppCatalog::pathKey(item->data(Qt::UserRole).toString()))
                ? Qt::Checked : Qt::Unchecked);
        }
    }
    void filter() {
        int visible = 0;
        const auto query = search_->text().trimmed();
        for (int i = 0; i < list_->count(); ++i) {
            auto *item = list_->item(i);
            const bool match = IrisAppCatalog::matches({item->data(Qt::UserRole + 1).toString(),
                item->data(Qt::UserRole).toString()}, query);
            item->setHidden(!match);
            visible += match;
        }
        if (!loaded_) return;
        status_->setText(list_->count() == 0 ? tr("No installed apps found. Choose an executable or a running app instead.")
            : visible == 0 ? tr("No apps match your search.") : tr("%1 of %2 apps").arg(visible).arg(list_->count()));
    }
    void append(const QStringList &paths) {
        auto selected = values();
        QSet<QString> keys;
        for (const auto &path : selected) keys.insert(IrisAppCatalog::pathKey(path));
        for (const auto &path : paths) {
            const auto key = IrisAppCatalog::pathKey(path);
            if (keys.contains(key)) continue;
            keys.insert(key);
            selected.append(path);
        }
        paths_->setPlainText(selected.join('\n'));
    }
    QLineEdit *search_;
    QListWidget *list_;
    QLabel *status_;
    QPlainTextEdit *paths_;
    bool loaded_ = false;
};
