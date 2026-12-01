#include "include/ui/widget/IrisLatencyPanel.hpp"

#include <QElapsedTimer>
#include <QFont>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QToolButton>

namespace {
constexpr int kRefreshMs = 60'000;
constexpr int kTimeoutMs = 6'000;
struct Target { const char *name; const char *https; };
constexpr std::array targets{
    Target{"YouTube", "https://www.youtube.com/"},
    Target{"X / Twitter", "https://x.com/"},
    Target{"Telegram", "https://telegram.org/"},
    Target{"Discord", "https://discord.com/"},
    Target{"GitHub", "https://github.com/"},
};
}

IrisLatencyPanel::IrisLatencyPanel(QWidget *parent)
    : QFrame(parent), manager_(new QNetworkAccessManager(this)), timer_(new QTimer(this)),
      refresh_(new QToolButton(this)), subtitle_(new QLabel(this)) {
    static_assert(targets.size() == TargetCount);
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
    subtitle_->setObjectName("irisLatencyHint");
    subtitle_->setWordWrap(true);
    grid->addWidget(title, 0, 0, 1, 2);
    grid->addWidget(refresh_, 0, 3, Qt::AlignRight);
    for (std::size_t i = 0; i < targets.size(); ++i) {
        auto *label = new QLabel(QString::fromLatin1(targets[i].name), this);
        values_[i] = new QLabel(this);
        values_[i]->setObjectName("irisLatencyValue");
        values_[i]->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        auto f = values_[i]->font();
        f.setStyleHint(QFont::Monospace);
        values_[i]->setFont(f);
        auto *row = new QFrame(this);
        row->setObjectName("irisServiceRow");
        auto *line = new QHBoxLayout(row);
        line->setContentsMargins(5, 2, 5, 2);
        line->setSpacing(3);
        line->addWidget(label, 1);
        line->addWidget(values_[i]);
        grid->addWidget(row, int(i / 2) + 1, int(i % 2) * 2, 1, 2);
    }
    grid->addWidget(subtitle_, int((targets.size() + 1) / 2) + 1, 0, 1, 4);
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(2, 1);
    connect(timer_, &QTimer::timeout, this, &IrisLatencyPanel::refresh);
    connect(refresh_, &QToolButton::clicked, this, [this] {
        refresh();
        if (timer_->isActive()) timer_->start(kRefreshMs);
    });
    renderInactive();
}

void IrisLatencyPanel::setValue(std::size_t i, const QString &value, const QString &detail) {
    values_[i]->setText(value);
    values_[i]->setAccessibleName(QString::fromLatin1(targets[i].name) + QStringLiteral(": ") + value);
    values_[i]->setToolTip(detail);
}

void IrisLatencyPanel::renderInactive() {
    for (std::size_t i = 0; i < targets.size(); ++i) setValue(i, QStringLiteral("—"));
    if (profileId_ < 0) subtitle_->setText(tr("Checks start after connecting"));
    else if (!mixedInbound_) subtitle_->setText(tr("Local proxy disabled"));
    else subtitle_->setText(tr("HTTPS via profile · every minute"));
    refresh_->setEnabled(profileId_ >= 0 && mixedInbound_);
}

void IrisLatencyPanel::discard() {
    ++revision_; // Cancellation callbacks must not paint previous profiles' results.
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
    if (isVisible() && profileId_ >= 0 && mixedInbound_) {
        refresh();
        timer_->start(kRefreshMs);
    }
}

void IrisLatencyPanel::showEvent(QShowEvent *event) {
    QFrame::showEvent(event);
    if (profileId_ >= 0 && mixedInbound_) {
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
    if (!isVisible() || window()->isMinimized() || profileId_ < 0 || !mixedInbound_ || proxy_.type() != QNetworkProxy::HttpProxy) return;
    for (auto *r : replies_) if (r) return;
    manager_->setProxy(proxy_);
    manager_->clearConnectionCache();
    refresh_->setEnabled(false);
    const auto generation = ++revision_;
    for (std::size_t i = 0; i < targets.size(); ++i) {
        auto url = QUrl(QString::fromLatin1(targets[i].https));
        QNetworkRequest req(url);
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
            refresh_->setEnabled(profileId_ >= 0 && mixedInbound_);
        });
    }
}
