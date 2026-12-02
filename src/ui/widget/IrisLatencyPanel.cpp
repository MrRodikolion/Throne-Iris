#include "include/ui/widget/IrisLatencyPanel.hpp"

#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QElapsedTimer>
#include <QGridLayout>
#include <QGraphicsOpacityEffect>
#include <QPainter>
#include <QPropertyAnimation>
#include <QHeaderView>
#include <QLabel>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QSet>
#include <QTableWidget>
#include <QTimer>
#include <QToolButton>
#include <algorithm>

#include "include/global/Configs.hpp"
#include "include/ui/widget/ElidingLabel.hpp"
#include "include/ui/widget/IrisMotion.hpp"

namespace {
constexpr int kRefreshMs = 60'000;
constexpr int kTimeoutMs = 6'000;

class EditCell final : public QToolButton {
public:
    explicit EditCell(QWidget *parent)
        : QToolButton(parent), hover_(this, [this] { update(); }), press_(this, [this] { update(); }) {
        connect(this, &QAbstractButton::pressed, this, [this] { press_.to(1.0, 75); });
        connect(this, &QAbstractButton::released, this, [this] { press_.to(0.0, 115); });
    }
protected:
    void enterEvent(QEnterEvent *e) override { hover_.to(1.); QToolButton::enterEvent(e); }
    void leaveEvent(QEvent *e) override { hover_.to(0.); QToolButton::leaveEvent(e); }
    void paintEvent(QPaintEvent *e) override {
        QToolButton::paintEvent(e);
        if (hover_.value() <= 0. && press_.value() <= 0.) return;
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        auto shade = palette().color(QPalette::Link);
        shade.setAlphaF(.13 * hover_.value() + .15 * press_.value());
        painter.setPen(Qt::NoPen);
        painter.setBrush(shade);
        painter.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 3, 3);
    }
private:
    IrisMotion::Progress hover_;
    IrisMotion::Progress press_;
};

QString settingsPath() {
    return QDir(Configs::GetBasePath()).filePath(QStringLiteral("iris-site-latency.ini"));
}
}

IrisLatencyPanel::IrisLatencyPanel(QWidget *parent)
    : QFrame(parent), manager_(new QNetworkAccessManager(this)), timer_(new QTimer(this)),
      refresh_(new QToolButton(this)), previous_(new QToolButton(this)), next_(new QToolButton(this)),
      subtitle_(new ElidingLabel(this)), pageIndicator_(new QLabel(this)) {
    setObjectName("irisLatencyPanel");
    setAccessibleName(tr("Site response times"));
    auto *grid = new QGridLayout(this);
    grid->setContentsMargins(0, 3, 0, 4);
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(3);
    auto *title = new QLabel(tr("Site response times"), this);
    title->setObjectName("irisLatencyTitle");
    refresh_->setText(QStringLiteral("↻"));
    refresh_->setObjectName("irisLatencyRefresh");
    refresh_->setAccessibleName(tr("Refresh site response times"));
    refresh_->setToolTip(tr("Refresh site response times"));
    refresh_->setAutoRaise(true);
    refresh_->setFixedSize(28, 24);
    refresh_->setFocusPolicy(Qt::StrongFocus);
    subtitle_->setObjectName("irisLatencyHint");
    subtitle_->setTextFormat(Qt::PlainText);
    subtitle_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto *heading = new QHBoxLayout;
    heading->addWidget(title, 1);
    heading->addWidget(refresh_);
    grid->addLayout(heading, 0, 0, 1, 2);
    for (qsizetype i = 0; i < PageSize; ++i) {
        names_[i] = new ElidingLabel(this);
        names_[i]->setObjectName("irisLatencyName");
        names_[i]->setTextFormat(Qt::PlainText);
        names_[i]->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        values_[i] = new ElidingLabel(this);
        values_[i]->setObjectName("irisLatencyValue");
        values_[i]->setTextFormat(Qt::PlainText);
        values_[i]->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        values_[i]->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        auto f = values_[i]->font();
        f.setStyleHint(QFont::Monospace);
        values_[i]->setFont(f);
        auto *row = new QFrame(this);
        row->setObjectName("irisServiceRow");
        auto *line = new QHBoxLayout(row);
        line->setContentsMargins(5, 2, 5, 2);
        line->setSpacing(3);
        line->addWidget(names_[i], 3);
        line->addWidget(values_[i], 2);
        grid->addWidget(row, int(i / 2) + 1, int(i % 2));
    }
    auto *edit = new EditCell(this);
    edit->setText(tr("Edit sites"));
    edit->setAccessibleName(edit->text());
    edit->setObjectName("irisLatencyEdit");
    edit->setFocusPolicy(Qt::StrongFocus);
    edit->setCursor(Qt::PointingHandCursor);
    edit->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    grid->addWidget(edit, 3, 1);
    connect(edit, &QToolButton::clicked, this, &IrisLatencyPanel::editTargets);

    auto *footerWidget = new QWidget(this);
    footerWidget->setFixedHeight(23);
    auto *footer = new QHBoxLayout(footerWidget);
    footer->setContentsMargins(0, 0, 0, 0);
    footer->setSpacing(3);
    footer->addWidget(subtitle_, 1);
    for (auto *button : {previous_, next_}) {
        button->setAutoRaise(true);
        button->setFocusPolicy(Qt::StrongFocus);
        button->setFixedWidth(20);
    }
    previous_->setText(QStringLiteral("‹"));
    previous_->setAccessibleName(tr("Previous sites"));
    previous_->setToolTip(previous_->accessibleName());
    next_->setText(QStringLiteral("›"));
    next_->setAccessibleName(tr("Next sites"));
    next_->setToolTip(next_->accessibleName());
    footer->addWidget(previous_);
    footer->addWidget(pageIndicator_);
    footer->addWidget(next_);
    grid->addWidget(footerWidget, 4, 0, 1, 2);
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(1, 1);
    connect(previous_, &QToolButton::clicked, this, [this] { --page_; renderPage(); });
    connect(next_, &QToolButton::clicked, this, [this] { ++page_; renderPage(); });
    connect(timer_, &QTimer::timeout, this, &IrisLatencyPanel::refresh);
    connect(refresh_, &QToolButton::clicked, this, [this] {
        refresh();
        if (timer_->isActive()) timer_->start(kRefreshMs);
    });
    QSettings storage(settingsPath(), QSettings::IniFormat);
    applyTargets(IrisLatencyTargets::load(storage));
}

void IrisLatencyPanel::editTargets() {
    using namespace IrisLatencyTargets;
    QDialog dialog(this);
    dialog.setObjectName("irisLatencyEditor");
    dialog.setWindowTitle(tr("Edit sites"));
    dialog.resize(620, 385);
    auto *layout = new QVBoxLayout(&dialog);
    auto *intro = new QLabel(tr("Choose up to %1 HTTPS sites to check through the active profile.").arg(MaxSites), &dialog);
    intro->setWordWrap(true);
    layout->addWidget(intro);
    auto *table = new QTableWidget(0, 2, &dialog);
    table->setObjectName("irisLatencyEditorTable");
    table->setAccessibleName(tr("Sites to check"));
    table->setHorizontalHeaderLabels({tr("Site name"), tr("HTTPS URL")});
    table->verticalHeader()->hide();
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Interactive);
    table->setColumnWidth(0, 150);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    layout->addWidget(table, 1);
    auto *tools = new QHBoxLayout;
    auto *add = new QPushButton(tr("Add site"), &dialog);
    add->setObjectName("irisLatencyAdd");
    auto *remove = new QPushButton(tr("Remove selected"), &dialog);
    remove->setObjectName("irisLatencyRemove");
    auto *reset = new QPushButton(tr("Restore defaults"), &dialog);
    reset->setObjectName("irisLatencyReset");
    for (auto *button : {add, remove, reset}) button->setAutoDefault(false);
    tools->addWidget(add);
    tools->addWidget(remove);
    tools->addStretch();
    tools->addWidget(reset);
    layout->addLayout(tools);
    auto *notice = new QLabel(&dialog);
    notice->setObjectName("irisLatencyEditorNotice");
    notice->setWordWrap(true);
    notice->setTextFormat(Qt::PlainText);
    layout->addWidget(notice);
    notice->setMinimumHeight(notice->fontMetrics().lineSpacing() * 2);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(buttons);

    const auto updateActions = [=] {
        add->setEnabled(table->rowCount() < MaxSites);
        remove->setEnabled(table->selectionModel()->hasSelection());
        notice->setText(table->rowCount() == 0 ? tr("No sites selected. Saving disables these checks.") : QString());
    };
    const auto append = [=](const Site &site) {
        const auto row = table->rowCount();
        table->insertRow(row);
        table->setItem(row, 0, new QTableWidgetItem(site.name));
        table->setItem(row, 1, new QTableWidgetItem(site.url.toString()));
    };
    const auto fill = [=](const Sites &sites) {
        table->setRowCount(0);
        for (const auto &site : sites) append(site);
        updateActions();
    };
    fill(targets_);
    connect(table, &QTableWidget::itemSelectionChanged, &dialog, updateActions);
    connect(add, &QPushButton::clicked, &dialog, [=] {
        append({});
        const auto row = table->rowCount() - 1;
        table->setCurrentCell(row, 0);
        table->editItem(table->item(row, 0));
        updateActions();
    });
    connect(remove, &QPushButton::clicked, &dialog, [=] {
        auto rows = table->selectionModel()->selectedRows();
        std::sort(rows.begin(), rows.end(), [](const QModelIndex &a, const QModelIndex &b) { return a.row() > b.row(); });
        for (const auto &index : rows) table->removeRow(index.row());
        updateActions();
    });
    connect(reset, &QPushButton::clicked, &dialog, [=] { fill(defaults()); });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    Sites replacement;
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        replacement.clear();
        QSet<QUrl> seen;
        for (int row = 0; row < table->rowCount(); ++row) {
            const auto name = table->item(row, 0)->text().simplified();
            const auto url = website(table->item(row, 1)->text());
            if (name.isEmpty() || name.size() > 80 || url.isEmpty() || seen.contains(url)) {
                table->setCurrentCell(row, name.isEmpty() || name.size() > 80 ? 0 : 1);
                QString problem;
                if (name.isEmpty() || name.size() > 80) problem = tr("Enter a site name (1–80 characters).");
                else if (url.isEmpty()) problem = tr("Enter an HTTPS website URL without credentials or a custom port.");
                else problem = tr("This URL is already on the list.");
                notice->setText(tr("Row %1: %2").arg(row + 1).arg(problem));
                table->setFocus();
                return;
            }
            replacement << Site{name, url};
            seen.insert(url);
        }
        QSettings storage(settingsPath(), QSettings::IniFormat);
        if (!save(storage, replacement)) {
            notice->setText(tr("Could not save the list. Your changes have not been applied."));
            return;
        }
        dialog.accept();
    });
    // Fade only the small table; the dialog and all hit targets open immediately.
    if (IrisMotion::enabled(table)) {
        auto *fade = new QGraphicsOpacityEffect(table);
        fade->setOpacity(.83);
        table->setGraphicsEffect(fade);
        auto *transition = new QPropertyAnimation(fade, "opacity", &dialog);
        transition->setDuration(125);
        transition->setStartValue(.83);
        transition->setEndValue(1.);
        transition->setEasingCurve(QEasingCurve::OutCubic);
        connect(transition, &QPropertyAnimation::finished, table, [table, fade] {
            if (table->graphicsEffect() == fade) table->setGraphicsEffect(nullptr);
        });
        QTimer::singleShot(0, transition, [transition] { transition->start(QAbstractAnimation::DeleteWhenStopped); });
    }
    if (dialog.exec() == QDialog::Accepted && replacement != targets_) applyTargets(replacement);
}

void IrisLatencyPanel::applyTargets(const IrisLatencyTargets::Sites &targets) {
    timer_->stop();
    discard();
    targets_ = targets;
    replies_.resize(targets_.size());
    replies_.fill(nullptr);
    page_ = 0;
    renderInactive();
    if (isVisible() && canProbe()) {
        refresh();
        timer_->start(kRefreshMs);
    }
}

bool IrisLatencyPanel::canProbe() const {
    return !targets_.isEmpty() && profileId_ >= 0 && mixedInbound_ && proxy_.type() == QNetworkProxy::HttpProxy;
}

void IrisLatencyPanel::renderPage() {
    const auto pageCount = qMax<qsizetype>(1, (targets_.size() + PageSize - 1) / PageSize);
    page_ = qBound<qsizetype>(0, page_, pageCount - 1);
    previous_->setVisible(pageCount > 1);
    next_->setVisible(pageCount > 1);
    pageIndicator_->setVisible(pageCount > 1);
    previous_->setEnabled(page_ > 0);
    next_->setEnabled(page_ + 1 < pageCount);
    pageIndicator_->setText(QStringLiteral("%1/%2").arg(page_ + 1).arg(pageCount));
    for (qsizetype slot = 0; slot < PageSize; ++slot) {
        const auto i = page_ * PageSize + slot;
        const bool present = i < targets_.size();
        const auto name = present ? targets_[i].name : QString();
        names_[slot]->setText(name);
        names_[slot]->setToolTip(present ? QStringLiteral("<qt>%1</qt>").arg(name.toHtmlEscaped()) : QString());
        values_[slot]->setText(present ? results_[i].text : QString());
        values_[slot]->setAccessibleName(present ? name + QStringLiteral(": ") + results_[i].text : QString());
        values_[slot]->setToolTip(present ? results_[i].detail : QString());
    }
}

void IrisLatencyPanel::setValue(qsizetype i, const QString &value, const QString &detail) {
    results_[i] = {value, detail};
    if (i / PageSize != page_) return;
    auto *label = values_[i % PageSize];
    label->setText(value);
    label->setAccessibleName(targets_[i].name + QStringLiteral(": ") + value);
    label->setToolTip(detail);
}

void IrisLatencyPanel::renderInactive() {
    results_.fill({}, targets_.size());
    if (targets_.isEmpty()) subtitle_->setText(tr("No sites selected."));
    else if (profileId_ < 0) subtitle_->setText(tr("Checks start after connecting"));
    else if (!mixedInbound_) subtitle_->setText(tr("Local proxy disabled"));
    else subtitle_->setText(tr("HTTPS via profile · every minute"));
    refresh_->setEnabled(canProbe());
    renderPage();
}

void IrisLatencyPanel::discard() {
    ++revision_; // Aborted callbacks cannot index or paint a replacement list.
    for (auto *&reply : replies_) {
        if (!reply) continue;
        auto *current = reply;
        reply = nullptr;
        current->abort();
    }
    manager_->clearConnectionCache();
}

void IrisLatencyPanel::setConnection(int profileId, bool mixedInbound, const QNetworkProxy &proxy) {
    if (profileId_ == profileId && mixedInbound_ == mixedInbound && proxy_ == proxy) return;
    timer_->stop();
    discard();
    profileId_ = profileId;
    mixedInbound_ = mixedInbound;
    proxy_ = proxy;
    renderInactive();
    if (isVisible() && canProbe()) {
        refresh();
        timer_->start(kRefreshMs);
    }
}

void IrisLatencyPanel::showEvent(QShowEvent *event) {
    QFrame::showEvent(event);
    if (canProbe()) {
        refresh();
        timer_->start(kRefreshMs);
    }
}

void IrisLatencyPanel::hideEvent(QHideEvent *event) {
    timer_->stop();
    discard();
    renderInactive();
    QFrame::hideEvent(event);
}

void IrisLatencyPanel::refresh() {
    // Never send these probes directly or while hidden, disconnected, or in transition.
    if (!isVisible() || window()->isMinimized() || !canProbe()) return;
    for (auto *r : replies_) if (r) return;
    manager_->setProxy(proxy_);
    manager_->clearConnectionCache();
    refresh_->setEnabled(false);
    const auto generation = ++revision_;
    for (qsizetype i = 0; i < targets_.size(); ++i) {
        QNetworkRequest req(targets_[i].url);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
        req.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
        req.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
        req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
        req.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
        req.setTransferTimeout(kTimeoutMs);
        QElapsedTimer clock;
        clock.start();
        auto *reply = manager_->head(req);
        replies_[i] = reply;
        setValue(i, QStringLiteral("…"));
        // A hard deadline also bounds stalled DNS, TLS and proxy negotiation.
        QTimer::singleShot(kTimeoutMs, reply, [reply] { if (reply->isRunning()) reply->abort(); });
        connect(reply, &QNetworkReply::finished, this, [this, reply, i, generation, clock] {
            reply->deleteLater();
            if (generation != revision_) return;
            replies_[i] = nullptr;
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (status > 0 && status != 407) {
                setValue(i, tr("%1 ms").arg(clock.elapsed()), tr("HTTPS response: HTTP %1. Includes proxy, TLS and server response time.").arg(status));
            } else {
                setValue(i, tr("Unavailable"), tr("No HTTPS response through the active local proxy."));
            }
            for (auto *r : replies_) if (r) return;
            refresh_->setEnabled(canProbe());
        });
    }
}
