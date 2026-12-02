#pragma once

#include <QAbstractProxyModel>
#include <QCoreApplication>
#include <QPainter>
#include <QTreeView>

// Unlike an overlaid QLabel this hint cannot retain stale visibility, obscure
// newly inserted rows or hide the tree that keeps the live subscription awake.
class IrisConnectionsView final : public QTreeView {
public:
    using QTreeView::QTreeView;

    QString emptyMessage() const {
        if (!model() || model()->rowCount(rootIndex()) != 0) return {};
        const auto *proxy = qobject_cast<const QAbstractProxyModel *>(model());
        return QCoreApplication::translate("MainWindow",
            proxy && proxy->sourceModel() && proxy->sourceModel()->rowCount() != 0
                ? "No connections match the filters" : "No active connections");
    }

protected:
    void paintEvent(QPaintEvent *event) override {
        QTreeView::paintEvent(event);
        const auto text = emptyMessage();
        if (text.isEmpty()) return;
        QPainter painter(viewport());
        painter.setPen(palette().color(QPalette::PlaceholderText));
        painter.drawText(viewport()->rect().adjusted(8, 2, -8, -2), Qt::AlignCenter | Qt::TextWordWrap, text);
    }
};
