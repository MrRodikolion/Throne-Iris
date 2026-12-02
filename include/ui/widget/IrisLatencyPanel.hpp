#pragma once
#include <QFrame>
#include <QNetworkProxy>
#include <array>

#include "include/ui/widget/IrisLatencyTargets.hpp"

class QLabel;
class QNetworkAccessManager;
class QNetworkReply;
class QTimer;
class QToolButton;

// A lightweight HTTPS response-time check, never a scan, speed test or ICMP ping.
class IrisLatencyPanel final : public QFrame {
    Q_OBJECT
public:
    explicit IrisLatencyPanel(QWidget *parent = nullptr);
    void setConnection(int profileId, bool mixedInbound, const QNetworkProxy &proxy);
protected:
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
private:
    void refresh();
    void discard();
    void editTargets();
    void applyTargets(const IrisLatencyTargets::Sites &targets);
    void renderPage();
    void renderInactive();
    void setValue(qsizetype i, const QString &value, const QString &detail = {});
    bool canProbe() const;

    static constexpr qsizetype PageSize = 5;
    struct Value { QString text = QStringLiteral("—"); QString detail; };
    IrisLatencyTargets::Sites targets_;
    QList<Value> results_;
    QList<QNetworkReply *> replies_;
    std::array<QLabel *, PageSize> names_{};
    std::array<QLabel *, PageSize> values_{};
    QNetworkAccessManager *manager_;
    QTimer *timer_;
    QToolButton *refresh_;
    QToolButton *previous_;
    QToolButton *next_;
    QLabel *subtitle_;
    QLabel *pageIndicator_;
    QNetworkProxy proxy_;
    int profileId_ = -1;
    bool mixedInbound_ = false;
    quint64 revision_ = 0;
    qsizetype page_ = 0;
};
