#pragma once

#include <QCoreApplication>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QSplitter>
#include <QVBoxLayout>

namespace IrisLinearLayout {

inline QLabel *label(QWidget *parent, const QString &text, const char *name) {
    auto *result = new QLabel(text, parent);
    result->setObjectName(QLatin1String(name));
    return result;
}

// Reuse the real profile model/views, connection controls and monitor.
// No presentation object owns session state or dispatches network operations.
inline QWidget *attach(QWidget *page, QWidget *connection, QWidget *latency,
                       QWidget *monitor, QWidget *modes, QWidget *profiles) {
    auto *workspace = new QFrame(page);
    workspace->setObjectName(QStringLiteral("irisLinearWorkspace"));
    auto *outer = new QVBoxLayout(workspace);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    auto *masthead = new QFrame(workspace);
    masthead->setObjectName(QStringLiteral("irisLinearMasthead"));
    auto *heading = new QHBoxLayout(masthead);
    heading->setContentsMargins(15, 6, 15, 6);
    heading->setSpacing(8);
    auto *mark = new QFrame(masthead);
    mark->setObjectName(QStringLiteral("irisLinearMark"));
    mark->setFixedSize(9, 9);
    heading->addWidget(mark);
    heading->addWidget(label(masthead, QCoreApplication::translate("MainWindow", "Home"), "irisLinearTitle"));
    heading->addStretch();
    heading->addWidget(label(masthead, QStringLiteral("THRONE / IRIS"), "irisLinearWordmark"));
    outer->addWidget(masthead);

    auto *columns = new QSplitter(Qt::Horizontal, workspace);
    columns->setObjectName(QStringLiteral("irisLinearColumns"));
    columns->setChildrenCollapsible(false);
    columns->setHandleWidth(1);
    auto *main = new QFrame(columns);
    main->setObjectName(QStringLiteral("irisLinearProfiles"));
    auto *mainLayout = new QVBoxLayout(main);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);
    mainLayout->addWidget(profiles, 1);

    auto *rail = new QFrame(columns);
    rail->setObjectName(QStringLiteral("irisLinearRail"));
    auto *railLayout = new QVBoxLayout(rail);
    railLayout->setContentsMargins(12, 12, 12, 8);
    railLayout->setSpacing(7);
    if (connection) railLayout->addWidget(connection);
    if (modes) railLayout->addWidget(modes);
    if (latency) railLayout->addWidget(latency);
    if (monitor) railLayout->addWidget(monitor, 1);
    else railLayout->addStretch();

    columns->addWidget(main);
    columns->addWidget(rail);
    columns->setStretchFactor(0, 3);
    columns->setStretchFactor(1, 2);
    columns->setSizes({660, 440});
    outer->addWidget(columns, 1);

    // Descendant-only rules keep Settings, tray and other pages on the stock theme.
    // Palette roles respect the app's existing shortcuts, focus and selected-state colors.
    workspace->setStyleSheet(QStringLiteral(R"qss(
        QFrame#irisLinearWorkspace { border: 1px solid palette(mid); border-radius: 6px; }
        QFrame#irisLinearMasthead { background: palette(button); border: 0; border-bottom: 1px solid palette(mid); }
        QFrame#irisLinearMark { background: palette(link); border-radius: 2px; }
        QLabel#irisLinearTitle { background: transparent; font-size: 15px; font-weight: 700; }
        QLabel#irisLinearWordmark { background: transparent; font-size: 10px; font-weight: 650; color: palette(placeholder-text); }
        QFrame#irisLinearRail, QFrame#irisLinearProfiles { border: 0; }
        QSplitter#irisLinearColumns::handle { background: palette(mid); }
        QFrame#irisLinearRail QFrame#irisDashboard { background: palette(button); border: 1px solid palette(mid); border-radius: 5px; }
        QFrame#irisLinearRail QLabel#irisConnectionProfile { font-size: 17px; font-weight: 650; }
        QFrame#irisLinearRail QFrame#irisLatencyPanel { border-radius: 0px; }
        QFrame#irisLinearRail QFrame#irisServiceRow { border-bottom: 1px solid palette(mid); }
        QFrame#irisLinearRail QFrame[irisMonitorTile="true"] { border-radius: 4px; }
        QFrame#irisLinearProfiles QFrame#irisProfileBody { border: 0; border-radius: 0px; }
        QFrame#irisLinearProfiles QLabel#irisProfilesTitle { font-size: 17px; font-weight: 700; }
        QFrame#irisLinearProfiles QToolButton#irisTableAction { border-radius: 4px; padding: 4px 7px; }
    )qss"));
    return workspace;
}

} // namespace IrisLinearLayout
