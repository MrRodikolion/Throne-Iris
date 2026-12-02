#pragma once

#include <QCoreApplication>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QSplitter>
#include <QScrollArea>
#include <QVBoxLayout>

namespace IrisLinearLayout {

// Windows emoji fonts can paint regional-indicator pairs with a different
// advance than Qt measured. Use a compact ISO code in the dashboard title;
// names in the model, clipboard and tooltip are never modified.
inline QString dashboardTitle(const QString &name) {
    const auto scalars = name.toUcs4();
    QString out;
    out.reserve(name.size());
    auto flag = [](char32_t c) { return c >= 0x1F1E6 && c <= 0x1F1FF; };
    for (qsizetype i = 0; i < scalars.size(); ++i) {
        if (i + 1 < scalars.size() && flag(scalars[i]) && flag(scalars[i + 1])) {
            out += QLatin1Char('[');
            out += QLatin1Char(char('A' + scalars[i] - 0x1F1E6));
            out += QLatin1Char(char('A' + scalars[++i] - 0x1F1E6));
            out += QLatin1Char(']');
            if (i + 1 < scalars.size() && !QChar::isSpace(scalars[i+1])) out += QLatin1Char(' ');
        } else { const char32_t c = scalars[i]; out += QString::fromUcs4(&c, 1); }
    }
    return out;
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

    auto *columns = new QSplitter(Qt::Horizontal, workspace);
    columns->setObjectName(QStringLiteral("irisLinearColumns"));
    columns->setChildrenCollapsible(false);
    columns->setHandleWidth(1);
    auto *main = new QFrame(columns);
    main->setObjectName(QStringLiteral("irisLinearProfiles"));
    // These are layout contracts, not live text size hints. A traffic value
    // growing a digit must not take horizontal space from either column.
    main->setMinimumWidth(264);
    main->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
    auto *mainLayout = new QVBoxLayout(main);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);
    mainLayout->addWidget(profiles, 1);

    auto *scroller = new QScrollArea(columns);
    scroller->setObjectName(QStringLiteral("irisMonitorScroll"));
    scroller->setFrameShape(QFrame::NoFrame);
    scroller->setWidgetResizable(true);
    scroller->setMinimumWidth(280);
    scroller->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
    scroller->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *rail = new QFrame;
    rail->setObjectName(QStringLiteral("irisLinearRail"));
    rail->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    for (auto *section : {connection, modes, latency, monitor}) {
        if (!section) continue;
        auto policy = section->sizePolicy();
        policy.setHorizontalPolicy(QSizePolicy::Ignored);
        section->setSizePolicy(policy);
    }
    auto *railLayout = new QVBoxLayout(rail);
    railLayout->setContentsMargins(8, 10, 8, 6);
    railLayout->setSpacing(7);
    if (connection) railLayout->addWidget(connection);
    if (modes) railLayout->addWidget(modes);
    if (latency) railLayout->addWidget(latency);
    if (monitor) railLayout->addWidget(monitor, 1);
    else railLayout->addStretch();

    columns->addWidget(main);
    scroller->setWidget(rail);
    columns->addWidget(scroller);
    columns->setStretchFactor(0, 1);
    columns->setStretchFactor(1, 1);
    columns->setSizes({660, 440});
    outer->addWidget(columns, 1);

    // Descendant-only rules keep Settings, tray and other pages on the stock theme.
    // Palette roles respect the app's existing shortcuts, focus and selected-state colors.
    workspace->setStyleSheet(QStringLiteral(R"qss(
        QFrame#irisLinearWorkspace { border: 1px solid palette(mid); border-radius: 6px; }
        QFrame#irisLinearRail, QFrame#irisLinearProfiles { border: 0; }
        QSplitter#irisLinearColumns::handle { background: palette(mid); }
        QScrollBar[irisSlimScroll="true"]:vertical { width: 6px; margin: 0px; background: transparent; border: 0; }
        QScrollBar[irisSlimScroll="true"]::handle:vertical { min-height: 24px; background: palette(link); border: 0; border-radius: 3px; }
        QScrollBar[irisSlimScroll="true"]::handle:vertical:hover, QScrollBar[irisSlimScroll="true"]::handle:vertical:pressed { background: palette(link); border: 1px solid palette(window-text); }
        QScrollBar[irisSlimScroll="true"]::add-line:vertical, QScrollBar[irisSlimScroll="true"]::sub-line:vertical { height: 0px; width: 0px; border: 0; }
        QScrollBar[irisSlimScroll="true"]::add-page:vertical, QScrollBar[irisSlimScroll="true"]::sub-page:vertical { background: transparent; }
        QSplitter#irisMonitorSplitter::handle:vertical { background: palette(mid); border-top: 3px solid palette(window); border-bottom: 3px solid palette(window); }
        QSplitter#irisMonitorSplitter::handle:vertical:hover { background: palette(link); }
        QFrame#irisLinearRail QFrame#irisDashboard { background: palette(button); border: 1px solid palette(mid); border-radius: 5px; }
        QFrame#irisLinearRail QLabel#irisConnectionProfile { font-size: 17px; font-weight: 650; }
        QFrame#irisLinearRail QLabel#irisConnectionProtocol { color: palette(placeholder-text); font-size: 11px; }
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
