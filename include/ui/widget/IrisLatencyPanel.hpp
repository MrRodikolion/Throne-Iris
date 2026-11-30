#pragma once
#include <QFrame>
#include <QNetworkProxy>
#include <array>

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
    void renderInactive();
    void setValue(std::size_t i, const QString &value, const QString &detail = {});
    static constexpr std::size_t TargetCount = 5;
    std::array<QLabel *, TargetCount> values_{};
    std::array<QNetworkReply *, TargetCount> replies_{};
    QNetworkAccessManager *manager_;
    QTimer *timer_;
    QToolButton *refresh_;
    QLabel *subtitle_;
    QNetworkProxy proxy_;
    int profileId_ = -1;
    bool mixedInbound_ = false;
    quint64 revision_ = 0;
};
