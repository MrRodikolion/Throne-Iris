#pragma once

#include "include/configs/IrisRuDef.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>

#include <array>
#include <cstddef>

class IrisDirectRulesEditor final : public QDialog {
    Q_DECLARE_TR_FUNCTIONS(IrisDirectRulesEditor)

public:
    using Kind = Configs::IrisRuDef::Kind;
    using Rules = Configs::IrisRuDef::Rules;

    IrisDirectRulesEditor(const Rules &rules, bool enabled, QWidget *parent)
        : QDialog(parent), rules_(rules) {
        setWindowTitle(tr("Direct bypass rules"));
        resize(580, 470);
        auto *layout = new QVBoxLayout(this);
        auto *intro = new QLabel(tr("Apps, domains and IP addresses on this list bypass the VPN. Existing routing rules and server assignments still take priority."), this);
        intro->setWordWrap(true);
        layout->addWidget(intro);
        if (!enabled) {
            auto *off = new QLabel(tr("Direct bypass is off. You can edit the list now; it starts applying when you turn the switch on."), this);
            off->setWordWrap(true);
            off->setObjectName(QStringLiteral("irisSectionHint"));
            layout->addWidget(off);
        }
        auto *bundled = new QCheckBox(tr("Include the built-in list of Russian services"), this);
        bundled->setChecked(rules_.useBundled);
        connect(bundled, &QCheckBox::toggled, this, [this](bool checked) { rules_.useBundled = checked; });
        layout->addWidget(bundled);
        auto *tabs = new QTabWidget(this);
        layout->addWidget(tabs, 1);
        addTab(tabs, Kind::App, tr("Apps"), tr("Executable name or full path"), tr("Examples: browser.exe or C:\\Apps\\browser.exe."));
        addTab(tabs, Kind::Domain, tr("Domains"), tr("Domain name"), tr("Example: example.org also matches its subdomains. Enter a domain, not a URL."));
        addTab(tabs, Kind::Network, tr("IP addresses"), tr("IP address or CIDR range"), tr("Examples: 192.0.2.10, 192.0.2.0/24 or 2001:db8::/32."));
        addBundledTab(tabs);

        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, this);
        auto *save = buttons->button(QDialogButtonBox::Save);
        save->setDefault(false);
        save->setAutoDefault(false);
        buttons->button(QDialogButtonBox::Cancel)->setAutoDefault(false);
        connect(buttons, &QDialogButtonBox::accepted, this, [this, tabs] {
            // If a user typed a new value and pressed Save directly, validate and commit it
            // rather than silently dropping the field. Existing selections are unchanged.
            for (auto &page : pages_) {
                if (page.input->text().trimmed() == selectedValue(page)) continue;
                if (!applyInput(page)) {
                    tabs->setCurrentWidget(page.widget);
                    page.input->setFocus();
                    return;
                }
            }
            accept();
        });
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        layout->addWidget(buttons);
    }

    const Rules &rules() const { return rules_; }

private:
    struct Page {
        Kind kind = Kind::App;
        QWidget *widget = nullptr;
        QListWidget *list = nullptr;
        QLineEdit *input = nullptr;
        QPushButton *apply = nullptr;
        QPushButton *remove = nullptr;
        QPushButton *newItem = nullptr;
        QLabel *error = nullptr;
    };

    Rules rules_;
    std::array<Page, 3> pages_;
    std::size_t pageCount_ = 0;

    QStringList &entries(Kind kind) {
        if (kind == Kind::App) return rules_.apps;
        if (kind == Kind::Domain) return rules_.domains;
        return rules_.networks;
    }

    static QString selectedValue(const Page &page) {
        const auto *item = page.list->currentItem();
        return item ? item->text() : QString{};
    }

    static void syncActions(Page &page) {
        const bool selected = page.list->currentRow() >= 0;
        const auto input = page.input->text().trimmed();
        page.apply->setText(selected ? tr("Update") : tr("Add"));
        page.apply->setEnabled(!input.isEmpty() && input != selectedValue(page));
        page.remove->setEnabled(selected);
        page.newItem->setEnabled(selected || !input.isEmpty());
    }

    static void showError(Page &page, const QString &error) {
        page.error->setText(error);
        page.error->setVisible(!error.isEmpty());
    }

    void startNew(Page &page) {
        page.list->setCurrentRow(-1);
        page.input->clear();
        page.input->setFocus();
    }

    bool applyInput(Page &page) {
        QString value;
        const int row = page.list->currentRow();
        if (const auto error = Configs::IrisRuDef::normalize(page.kind, page.input->text().trimmed(), value); !error.isEmpty()) {
            showError(page, error);
            return false;
        }
        auto &values = entries(page.kind);
        const auto duplicate = values.indexOf(value);
        if (duplicate >= 0 && duplicate != row) {
            showError(page, tr("This entry is already on the list."));
            return false;
        }
        if (row < 0) {
            values.append(value);
            page.list->addItem(value);
        } else {
            values[row] = value;
            page.list->item(row)->setText(value);
        }
        startNew(page);
        return true;
    }

    void addBundledTab(QTabWidget *tabs) {
        auto *page = new QWidget(tabs);
        auto *layout = new QVBoxLayout(page);
        auto *hint = new QLabel(tr("Uncheck a domain to exclude it and its subdomains from the built-in list. Personal rules still apply."), page);
        hint->setWordWrap(true);
        hint->setObjectName(QStringLiteral("irisSectionHint"));
        layout->addWidget(hint);
        auto *search = new QLineEdit(page);
        search->setPlaceholderText(tr("Search built-in domains"));
        search->setAccessibleName(search->placeholderText());
        search->setClearButtonEnabled(true);
        layout->addWidget(search);
        auto *list = new QListWidget(page);
        list->setAccessibleName(tr("Built-in domains"));
        list->setUniformItemSizes(true);
        layout->addWidget(list, 1);
        for (const auto &domain : Configs::IrisRuDef::bundledDomains()) {
            auto *row = new QListWidgetItem(domain, list);
            row->setFlags(row->flags() | Qt::ItemIsUserCheckable);
            row->setCheckState(rules_.excludedDomains.contains(domain) ? Qt::Unchecked : Qt::Checked);
        }
        connect(search, &QLineEdit::textChanged, this, [list](const QString &value) {
            const auto query = value.trimmed();
            for (int i = 0; i < list->count(); ++i) {
                auto *row = list->item(i);
                row->setHidden(!row->text().contains(query, Qt::CaseInsensitive));
            }
        });
        connect(list, &QListWidget::itemChanged, this, [this](const QListWidgetItem *item) {
            const auto domain = item->text();
            if (item->checkState() == Qt::Checked) rules_.excludedDomains.removeAll(domain);
            else if (!rules_.excludedDomains.contains(domain)) rules_.excludedDomains.append(domain);
        });
        if (list->count() == 0) {
            auto *empty = new QLabel(tr("The built-in domain list is unavailable."), page);
            layout->addWidget(empty);
            search->setEnabled(false);
        }
        tabs->addTab(page, tr("Built-in list"));
    }

    void addTab(QTabWidget *tabs, Kind kind, const QString &title, const QString &placeholder, const QString &example) {
        auto *page = &pages_[pageCount_++];
        page->kind = kind;
        page->widget = new QWidget(tabs);
        auto *layout = new QVBoxLayout(page->widget);
        page->list = new QListWidget(page->widget);
        page->list->setAccessibleName(title);
        page->list->addItems(entries(kind));
        page->list->setCurrentRow(-1);
        layout->addWidget(page->list, 1);

        auto *controls = new QHBoxLayout;
        page->newItem = new QPushButton(tr("New entry"), page->widget);
        page->remove = new QPushButton(tr("Remove selected"), page->widget);
        for (auto *button : {page->newItem, page->remove}) {
            button->setAutoDefault(false);
            controls->addWidget(button);
        }
        controls->addStretch();
        layout->addLayout(controls);

        auto *field = new QHBoxLayout;
        page->input = new QLineEdit(page->widget);
        page->input->setPlaceholderText(placeholder);
        page->input->setAccessibleName(placeholder);
        field->addWidget(page->input, 1);
        if (kind == Kind::App) {
            auto *browse = new QPushButton(tr("Browse…"), page->widget);
            browse->setAutoDefault(false);
            field->addWidget(browse);
            connect(browse, &QPushButton::clicked, this, [this, page] {
                const auto path = QFileDialog::getOpenFileName(this, tr("Choose an executable"));
                if (!path.isEmpty()) page->input->setText(path);
            });
        }
        page->apply = new QPushButton(page->widget);
        page->apply->setAutoDefault(false);
        field->addWidget(page->apply);
        layout->addLayout(field);
        auto *hint = new QLabel(example, page->widget);
        hint->setObjectName(QStringLiteral("irisSectionHint"));
        hint->setWordWrap(true);
        layout->addWidget(hint);
        page->error = new QLabel(page->widget);
        page->error->setWordWrap(true);
        page->error->setTextFormat(Qt::PlainText);
        page->error->hide();
        layout->addWidget(page->error);
        connect(page->list, &QListWidget::currentRowChanged, this, [page](int) {
            page->input->setText(selectedValue(*page));
            showError(*page, {});
            syncActions(*page);
        });
        connect(page->input, &QLineEdit::textChanged, this, [page] {
            showError(*page, {});
            syncActions(*page);
        });
        connect(page->input, &QLineEdit::returnPressed, this, [this, page] {
            if (page->apply->isEnabled()) applyInput(*page);
        });
        connect(page->apply, &QPushButton::clicked, this, [this, page] { applyInput(*page); });
        connect(page->newItem, &QPushButton::clicked, this, [this, page] { startNew(*page); });
        connect(page->remove, &QPushButton::clicked, this, [this, page] {
            const int row = page->list->currentRow();
            if (row < 0) return;
            entries(page->kind).removeAt(row);
            delete page->list->takeItem(row);
            startNew(*page);
        });
        syncActions(*page);
        tabs->addTab(page->widget, title);
    }
};
