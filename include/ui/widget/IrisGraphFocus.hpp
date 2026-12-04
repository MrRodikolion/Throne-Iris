#pragma once
#include <QDialog>
#include <QDialogButtonBox>
#include <QLayout>
#include <QVBoxLayout>

namespace IrisGraphFocus {
// Move the existing chart; do not copy samples or start a second collector.
// The window is modal so the Home widgets cannot be torn down by a second action.
inline void open(QWidget *owner, QWidget *chart, const QString &title) {
    if (!chart || !chart->parentWidget() || !chart->parentWidget()->layout()) return;
    auto *original = chart->parentWidget()->layout();
    auto *dialog = new QDialog(owner);
    dialog->setObjectName(QStringLiteral("irisExpandedGraph"));
    dialog->setWindowTitle(title);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowModality(Qt::WindowModal);
    auto *layout = new QVBoxLayout(dialog);
    layout->addWidget(chart, 1);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
    layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    QObject::connect(dialog, &QDialog::finished, chart, [chart, original] {
        original->addWidget(chart);
        chart->show();
    });
    dialog->showFullScreen();
    chart->show();
}
}
