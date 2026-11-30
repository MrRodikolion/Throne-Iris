#pragma once

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFrame>
#include <QHBoxLayout>
#include <QHash>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QSet>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <array>
#include <algorithm>
#include <utility>

namespace IrisUrlTest {
    struct Summary {
        int working = 0, failed = 0, connectOnly = 0, pending = 0, bestId = -1, bestMs = 0;
        std::array<int, 7> bins{};
    };

    inline Summary summarize(const QList<int> &ids, const QHash<int, int> &latencies, int connectOnlyValue) {
        Summary out;
        for (int id : ids) {
            const auto sample = latencies.constFind(id);
            if (sample == latencies.cend()) { ++out.pending; continue; }
            const int ms = sample.value();
            if (ms == connectOnlyValue) { ++out.connectOnly; continue; }
            if (ms <= 0) { ++out.failed; ++out.bins.back(); continue; }
            ++out.working;
            ++out.bins[ms <= 50 ? 0 : ms <= 100 ? 1 : ms <= 200 ? 2 : ms <= 300 ? 3 : ms <= 1000 ? 4 : 5];
            if (out.bestId < 0 || ms < out.bestMs) { out.bestId = id; out.bestMs = ms; }
        }
        return out;
    }

    inline QString tr(const char *text) { return QCoreApplication::translate("IrisUrlTest", text); }

    class Chart final : public QWidget {
    public:
        using QWidget::QWidget;
        Summary result;
        bool histogram = false;
    protected:
        void paintEvent(QPaintEvent *) override {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            const QColor green("#48a86c"), orange("#d79a44"), red("#e16b73");
            const auto muted = palette().color(QPalette::Mid);
            p.setPen(Qt::NoPen);
            if (!histogram) {
                const int total = result.working + result.failed + result.connectOnly + result.pending;
                const QRectF track(0, 1, width(), qMax(0, height() - 2));
                QPainterPath clip;
                clip.addRoundedRect(track, 4, 4);
                p.setClipPath(clip);
                p.fillRect(track, muted);
                if (!total) return;
                double x = 0;
                for (const auto &[n, color] : std::array{std::pair{result.working, green},
                        std::pair{result.connectOnly, orange}, std::pair{result.failed, red}}) {
                    const double w = track.width() * n / total;
                    p.fillRect(QRectF(x, 1, w, track.height()), color);
                    x += w;
                }
                return;
            }
            const std::array labels{QStringLiteral("≤50"), QStringLiteral("≤100"), QStringLiteral("≤200"),
                QStringLiteral("≤300"), QStringLiteral("≤1s"), QStringLiteral(">1s"), QStringLiteral("×")};
            const std::array colors{green, green, orange, orange, red, red, muted};
            const int peak = qMax(1, *std::max_element(result.bins.cbegin(), result.bins.cend()));
            const int labelHeight = p.fontMetrics().height() + 4;
            const double lane = width() / static_cast<double>(labels.size());
            const int bottom = height() - labelHeight;
            const int capacity = qMax(0, bottom - labelHeight - 2);
            p.setPen(muted);
            p.drawLine(0, bottom, width(), bottom);
            for (int i = 0; i < static_cast<int>(labels.size()); ++i) {
                const int n = result.bins[i], h = n ? qMax(3, capacity * n / peak) : 0;
                if (n) {
                    const double w = qMin(34.0, lane * .57);
                    p.setPen(Qt::NoPen);
                    p.setBrush(colors[i]);
                    p.drawRoundedRect(QRectF(i * lane + (lane - w) / 2, bottom - h, w, h), 3, 3);
                    p.setPen(palette().text().color());
                    p.drawText(QRectF(i * lane, bottom - h - labelHeight, lane, labelHeight), Qt::AlignCenter, QString::number(n));
                }
                p.setPen(palette().text().color());
                p.drawText(QRectF(i * lane, bottom + 1, lane, labelHeight), Qt::AlignCenter, labels[i]);
            }
        }
    };

    class Panel final : public QFrame {
    public:
        explicit Panel(int connectOnlyValue, QWidget *parent = nullptr)
            : QFrame(parent), connectOnlyValue_(connectOnlyValue) {
            setObjectName("irisUrlTestPanel");
            setProperty("irisMonitorTile", true);
            auto *layout = new QVBoxLayout(this);
            layout->setContentsMargins(8, 5, 8, 5);
            layout->setSpacing(4);
            auto *bar = new QHBoxLayout;
            heading_ = new QLabel(this);
            heading_->setTextFormat(Qt::PlainText);
            heading_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            bar->addWidget(heading_, 1);
            stop = new QToolButton(this);
            stop->setObjectName("irisUrlStop");
            stop->setText(tr("Stop"));
            bar->addWidget(stop);
            auto *collapse = new QToolButton(this);
            collapse->setObjectName("irisUrlCollapse");
            collapse->setText(QStringLiteral("▾"));
            collapse->setCheckable(true);
            collapse->setAccessibleName(tr("Collapse test details"));
            collapse->setToolTip(tr("Collapse test details"));
            bar->addWidget(collapse);
            layout->addLayout(bar);
            progress_ = new Chart(this);
            progress_->setFixedHeight(8);
            layout->addWidget(progress_);
            detail_ = new QWidget(this);
            auto *details = new QVBoxLayout(detail_);
            details->setContentsMargins(0, 0, 0, 1);
            details->setSpacing(4);
            counters_ = new QLabel(detail_);
            counters_->setWordWrap(true);
            details->addWidget(counters_);
            histogram_ = new Chart(detail_);
            histogram_->histogram = true;
            histogram_->setFixedHeight(79);
            histogram_->setAccessibleName(tr("Latency distribution"));
            details->addWidget(histogram_);
            auto *actions = new QHBoxLayout;
            bestLabel_ = new QLabel(detail_);
            bestLabel_->setTextFormat(Qt::PlainText);
            bestLabel_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            actions->addWidget(bestLabel_, 1);
            best = new QToolButton(detail_);
            best->setObjectName("irisUrlBest");
            best->setText(tr("Connect to best"));
            actions->addWidget(best);
            details->addLayout(actions);
            layout->addWidget(detail_);
            connect(collapse, &QToolButton::toggled, this, [this, collapse](bool collapsed) {
                detail_->setVisible(!collapsed);
                collapse->setText(collapsed ? QStringLiteral("▸") : QStringLiteral("▾"));
                const auto text = collapsed ? tr("Expand test details") : tr("Collapse test details");
                collapse->setAccessibleName(text);
                collapse->setToolTip(text);
            });
            ticker_.setInterval(250);
            connect(&ticker_, &QTimer::timeout, this, [this] { refresh(); });
            hide();
        }

        quint64 begin(int group, QList<int> ids) {
            group_ = group;
            ids_ = std::move(ids);
            wanted_ = QSet<int>(ids_.cbegin(), ids_.cend());
            values_.clear();
            names_.clear();
            running_ = true;
            stopped_ = false;
            finishedElapsedMs_ = 0;
            clock_.start();
            ticker_.start();
            show();
            refresh();
            return ++session_;
        }

        void accept(quint64 session, int id, QString name, int latency) {
            if (session != session_ || !wanted_.contains(id) || values_.contains(id)) return;
            values_.insert(id, latency);
            names_.insert(id, std::move(name));
            refresh();
        }

        void finish(quint64 session) {
            if (session != session_) return;
            if (running_) finishedElapsedMs_ = clock_.elapsed();
            running_ = false;
            ticker_.stop();
            refresh();
        }

        void refused(quint64 session) {
            if (session != session_) return;
            finish(session);
            hide();
        }

        void stopping() { stopped_ = true; refresh(); }
        void setContext(int group, bool canConnect) { currentGroup_ = group; canConnect_ = canConnect; refresh(); }
        int bestId() const { return summary_.bestId; }
        int groupId() const { return group_; }
        bool running() const { return running_; }

        QToolButton *stop = nullptr, *best = nullptr;
    private:
        void refresh() {
            summary_ = summarize(ids_, values_, connectOnlyValue_);
            const int total = static_cast<int>(ids_.size()), done = total - summary_.pending;
            QString status = running_ ? (stopped_ ? tr("Stopping…") : tr("URL test")) : (stopped_ ? tr("Stopped") : tr("URL test complete"));
            if (running_ && done > 0 && done < total && clock_.elapsed() > 1000)
                status += tr(" · ~%1 s left").arg(qRound(clock_.elapsed() / 1000.0 * (total - done) / done));
            const auto seconds = (running_ ? clock_.elapsed() : finishedElapsedMs_) / 1000;
            const auto elapsed = QStringLiteral("%1:%2").arg(seconds / 60).arg(seconds % 60, 2, 10, QLatin1Char('0'));
            heading_->setText(QStringLiteral("%1 · %2/%3 · %4").arg(status).arg(done).arg(total).arg(elapsed));
            heading_->setToolTip(heading_->text());
            counters_->setText(tr("%1 working  ·  %2 failed  ·  %3 %4")
                .arg(summary_.working).arg(summary_.failed).arg(summary_.pending).arg(running_ ? tr("pending") : tr("not tested")) +
                (summary_.connectOnly ? tr("  ·  %1 tunnel only").arg(summary_.connectOnly) : QString()));
            stop->setVisible(running_);
            stop->setEnabled(running_ && !stopped_);
            const bool hasBest = summary_.bestId >= 0;
            bestLabel_->setText(hasBest ? tr("Best: %1 · %2 ms").arg(names_.value(summary_.bestId)).arg(summary_.bestMs) : tr("No successful measurement yet"));
            bestLabel_->setToolTip(bestLabel_->text());
            best->setEnabled(!running_ && hasBest && currentGroup_ == group_ && canConnect_);
            progress_->result = histogram_->result = summary_;
            progress_->setAccessibleDescription(heading_->text());
            histogram_->setToolTip(tr("Successful URL tests by latency (ms); × shows failures"));
            progress_->update();
            histogram_->update();
        }

        int connectOnlyValue_, group_ = -1, currentGroup_ = -1;
        bool running_ = false, stopped_ = false, canConnect_ = false;
        quint64 session_ = 0;
        qint64 finishedElapsedMs_ = 0;
        QElapsedTimer clock_;
        QTimer ticker_;
        QList<int> ids_;
        QSet<int> wanted_;
        QHash<int, int> values_;
        QHash<int, QString> names_;
        Summary summary_;
        QLabel *heading_, *counters_, *bestLabel_;
        QWidget *detail_;
        Chart *progress_, *histogram_;
    };
}
