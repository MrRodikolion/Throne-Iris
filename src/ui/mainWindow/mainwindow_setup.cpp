#include <QShortcut>
#include <QTextEdit>
#include <QPlainTextEdit>
#include <QAbstractSpinBox>
#include "include/ui/mainwindow.h"
#include "include/ui/widget/IrisServerRoutesPage.hpp"
#include "include/ui/widget/IrisNavigation.hpp"
#include "include/ui/widget/IrisThemeChoices.hpp"
#include "include/ui/app/IrisDisplayScale.hpp"
#include <QScreen>
#include "include/ui/widget/IrisLinearLayout.hpp"
#include "include/ui/widget/IrisDirectRulesEditor.hpp"

#include "include/ui/mainWindow/MainWindowInternal.h"
#include "include/engine/EngineHost.h"
#include "include/engine/app/ExitController.h"
#include "include/api/RPC.h"
#include "include/api/remote/Router.hpp"
#include "include/api/remote/Server.hpp"
#include "include/engine/autoselector/AutoSelectorController.h"
#include "include/engine/tests/TestRunner.h"

#include <QMenu>
#include <array>

#include "include/configs/sub/GroupUpdater.hpp"
#include "include/configs/sub/RouteUpdater.hpp"
#include "include/engine/EditLocks.h"
#include "include/engine/EngineEvents.h"
#include "include/engine/Lifecycle.h"
#include "include/engine/ThreadCheck.h"
#include "include/engine/connection/ConnectionManager.h"
#include "include/engine/services/AssetUpdates.h"
#include "include/engine/services/GroupService.h"
#include "include/engine/services/SettingsService.h"
#include "include/engine/services/StatsService.h"
#include "include/engine/supervisor/CoreSupervisor.h"
#include "include/engine/vpn/VpnAuthController.h"
#include "include/global/PeriodicRunner.hpp"
#include "include/global/Logger.hpp"
#include "include/scanner/IpListUpdater.h"
#include "include/scanner/ScanManager.h"
#include "include/ui/stats/dialog_auto_selector.h"
#include "include/sys/KillSwitch.hpp"
#include "include/sys/AutoRun.hpp"
#include "include/sys/UrlScheme.hpp"

#include "include/ui/app/dialog_about.h"
#include "include/ui/setting/ThemeManager.hpp"
#include "include/ui/setting/Icon.hpp"
#include "include/ui/stats/dialog_traffic_stats.h"
#include "include/ui/stats/RuntimeStatsWidget.h"
#include "include/ui/widget/LiveChart.h"
#include "include/ui/widget/StartStopButton.hpp"
#include "include/ui/widget/IrisLatencyPanel.hpp"
#include "include/ui/widget/IrisProfileTitle.hpp"
#include <QHBoxLayout>
#include <QLabel>
#include <QScrollArea>
#include <QResizeEvent>
#include <QTabBar>
#include <QListView>
#include "include/ui/widget/IrisRowCard.hpp"
#include "include/ui/widget/IrisUrlTestPanel.hpp"

#include "include/configs/generate.h"
#include "include/database/GroupsRepo.h"
#include "include/database/ProfilesRepo.h"
#include "include/database/RoutesRepo.h"
#include "include/database/SettingsSchema.h"
#include "include/global/Common.h"

#include "include/ui/utils/ProfilesTableFilterHeader.h"
#include "include/ui/utils/ProfilesTableModel.h"
#include "include/ui/utils/PaneMask.h"
#include "include/ui/utils/ThemedIcon.hpp"

#include "include/ui/group/dialog_edit_group.h"
#include "include/ui/utils/NativeFileDialog.h"

#ifdef Q_OS_LINUX
#include <QDBusInterface>
#include <QDBusReply>
#endif

#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QSettings>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QScrollArea>
#include <QResizeEvent>
#include <QScrollBar>
#include <QStackedWidget>
#include <QStyle>
#include <QGraphicsOpacityEffect>
#include <QPropertyAnimation>
#include <QDesktopServices>
#include <QTimer>
#include <QMessageBox>
#include <QDir>
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
#include <QStyleHints>
#endif
#include <QFileDialog>
#include <QToolButton>
#include <QPushButton>
#include <QTextBrowser>
#include <include/global/HTTPRequestHelper.hpp>
#include "include/global/DeviceDetailsHelper.hpp"

namespace {
class IrisConnectionCard final : public QFrame {
public:
    using QFrame::QFrame;
protected:
    void resizeEvent(QResizeEvent *event) override {
        QFrame::resizeEvent(event);
        auto *row = qobject_cast<QBoxLayout *>(layout());
        if (!row) return;
        const auto direction = event->size().width() >= 574 ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom;
        if (row->direction() != direction) row->setDirection(direction);
    }
};
}

MainWindow *UI_InitMainWindow() {
    auto *window = new MainWindow;
    mainwindow = window;
    return window;
}

static bool themeUsesDarkLog(const QString &theme) {
    const auto lower = theme.toLower();
    if (lower == "irislight" || lower.contains("vista") || lower.contains("flatgray") || lower.contains("lightblue") || lower.contains("softpink")) {
        return false;
    }
    if (lower == "irislinear" || lower == "irisdark" || lower == "irisamoled" || lower.contains("qdarkstyle") || lower.contains("blacksoft")) {
        return true;
    }
    return isDarkMode();
}

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), ui(new Ui::MainWindow) {
    mainwindow = this;
    auto *host = Engine::host();
    connect(host->stats(), &Engine::StatsService::trafficLinesChanged, this, &MainWindow::set_traffic_lines);
    connect(host->stats(), &Engine::StatsService::trafficSampled, this, [this](const Stats::TrafficSample &s) {
        // An idle tick carries no status, and refresh_status("") would redo the whole status bar every second.
        if (s.coreRunning) refresh_status(s.status);
        add_traffic_point(s.monoMs, s.coreRunning, s.values, s.proxyDown, s.proxyUp, s.directDown, s.directUp);
        if (!s.creditedIds.isEmpty()) refresh_proxy_list(s.creditedIds);
    });
    connect(host->stats(), &Engine::StatsService::trafficStopped, this, [this] { refresh_status("STOP"); });
    connect(host->stats(), &Engine::StatsService::connectionsUpdated, this, &MainWindow::UpdateConnectionList);
    connect(host->connection(), &Engine::ConnectionManager::statusChanged, this, [this] { refresh_status(); });
    connect(host->connection(), &Engine::ConnectionManager::statusChanged, this, &MainWindow::refresh_action_states);
    connect(host->connection(), &Engine::ConnectionManager::busyChanged, this, &MainWindow::refresh_startstop_button);
    connect(host->connection(), &Engine::ConnectionManager::profileRowsChanged, this, [this](const QList<int> &ids) { refresh_proxy_list(ids); });
    connect(host->connection(), &Engine::ConnectionManager::restartReasonsChanged, this, &MainWindow::showRestartReasons);
    connect(host->vpnAuth(), &Engine::VpnAuthController::endpointStatusChanged, this, &MainWindow::showVpnEndpointStatus);
    connect(host->vpnAuth(), &Engine::VpnAuthController::exitStateChanged, this, [this] { refresh_status(); });
    connect(host, &Engine::EngineHost::statusChanged, this, [this] { refresh_status(); });
    connect(host, &Engine::EngineHost::testResultsCleared, this, [this](const QList<int> &groupIds) {
        for (const int gid : groupIds) {
            if (auto group = Configs::dataManager->groupsRepo->GetGroup(gid)) group->clearCalculatedColumnWidth();
        }
        refresh_proxy_list();
    });
    connect(host->exitController(), &Engine::ExitController::sessionPersisting, this, [this] {
        RegisterHiddenMenuShortcuts(true);
        RegisterHotkey(true);
        saveWindowState();
    });
    connect(host->exitController(), &Engine::ExitController::coreShutDown, this, [this] {
        HideWindow(this);
        tray->hide();
    });
    setAcceptDrops(true);
    SetDialogMessageSink([=,this](MwMessage cmd, const QStringList &args) {
        runOnUiThread([=,this]
        {
            dialog_message_impl(cmd, args);
        });
    });
    MW_handle_deeplink = [=,this](const QString &url) {
        runOnUiThread([=,this]
        {
            handle_deeplink_impl(url);
        });
    };
    MW_import_files = [=,this](const QStringList &paths) {
        runOnUiThread([=,this]
        {
            importFromFiles(paths);
        });
    };

    // Menu mirrors of settings that the API can change as well.
    const auto syncSettingsMirrors = [this] {
        const auto &settings = Configs::dataManager->settingsRepo;
        const QSignalBlocker rememberBlocker(ui->actionRemember_last_proxy);
        const QSignalBlocker lanBlocker(ui->actionAllow_LAN);
        ui->actionRemember_last_proxy->setChecked(settings->remember_enable);
        ui->actionAllow_LAN->setChecked(QStringList{"::", "0.0.0.0"}.contains(settings->inbound_address));
    };

    // AutoConnection, like the old runOnUiThread hop: direct for emits on the main thread, queued from workers.
    auto *engineEvents = Engine::EngineEvents::instance();
    connect(engineEvents, &Engine::EngineEvents::subscriptionNewGroup, this, [this](int gid) {
        refresh_groups();
        // Focused on creation, not when the download ends: by then the user may have moved to another tab.
        if (Configs::dataManager->groupsRepo->GetGroupsTabOrder().contains(gid)) ui->tabWidget->setCurrentIndex(groupId2TabIndex(gid));
    });
    connect(engineEvents, &Engine::EngineEvents::subscriptionFinished, this, [this](int, bool) { refresh_proxy_list({}, true); });
    connect(engineEvents, &Engine::EngineEvents::subscriptionDiff, this, [](const QString &title, const QString &body) {
        MessageBoxScrollable(title, body);
    });
    connect(engineEvents, &Engine::EngineEvents::groupOrderChanged, this, [this](const QList<int> &groupIds) {
        if (groupIds.contains(Configs::dataManager->settingsRepo->current_group)) refresh_proxy_list({}, true);
    });
    connect(engineEvents, &Engine::EngineEvents::groupsChanged, this, [this] {
        refresh_groups();
        profilesTableModel->invalidateAddresses();
    });
    connect(engineEvents, &Engine::EngineEvents::profilesRemoved, this, [this](const QList<int> &) {
        refresh_proxy_list({}, true, RefreshAnchor::Removal);
    });
    connect(engineEvents, &Engine::EngineEvents::profilesChanged, this, [this](const QList<int> &) { refresh_proxy_list({}, true); });
    // The title and tray tooltip name the routing profile in effect.
    connect(engineEvents, &Engine::EngineEvents::routesChanged, this, [this] { refresh_status(); });
    connect(engineEvents, &Engine::EngineEvents::settingsChanged, this, [this, syncSettingsMirrors](const QStringList &keys) {
        applySettingsUi(Configs::SettingsSchema::EffectsOf(keys));
        refresh_status();
        syncSettingsMirrors();
    });

    AutoRun_FixTaskIfNeeded();
    AutoRun_MigrateIfNeeded();

    UrlScheme_RegisterIfNeeded();

    auto &theme = Configs::dataManager->settingsRepo->theme;
    if (theme != "IrisLight" && theme != "IrisDark" && theme != "IrisAmoled" && theme != "IrisLinear") {
        theme = "IrisLinear";
    }
    themeManager()->ApplyTheme(Configs::dataManager->settingsRepo->theme);
    ui->setupUi(this);

    // The same actions outlive their placement, so tray, keyboard and the command palette keep working.
    auto *pages = new QStackedWidget(ui->centralwidget);
    pages->setObjectName("irisPages");
    auto *home = new QWidget(pages);
    home->setObjectName("irisHomePage");
    auto *homeLayout = new QVBoxLayout(home);
    homeLayout->setContentsMargins(9, 5, 9, 0);
    homeLayout->setSpacing(0);
    auto *profileSidebar = new QFrame(pages);
    profileSidebar->setObjectName("irisProfileSidebar");
    auto *profileTable = new QFrame(ui->irisProfilesPane);
    profileTable->setObjectName("irisProfileBody");
    profileTable->setMinimumWidth(260);
    // Split the views without duplicating the model or moving them to a new navigation page.
    for (auto *layout : {ui->irisSourcesLayout, ui->irisProfileTableLayout}) {
        ui->irisProfilesLayout->removeItem(layout);
        layout->setParent(nullptr);
        layout->setContentsMargins(12, 10, 12, 10);
        layout->setSpacing(8);
    }
    profileSidebar->setLayout(ui->irisSourcesLayout);
    profileTable->setLayout(ui->irisProfileTableLayout);
    ui->irisSourceList->setMaximumWidth(QWIDGETSIZE_MAX);
    ui->irisSourceList->setMinimumHeight(0);
    ui->irisSourceList->setMaximumHeight(QWIDGETSIZE_MAX);
    ui->irisSourceList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    ui->irisSourceList->setUniformItemSizes(true);
    ui->irisSourcesLayout->setStretch(1, 1);
    auto *profileActions = new QHBoxLayout;
    profileActions->setSpacing(5);
    ui->irisSourcesLayout->removeWidget(ui->irisAddSource);
    ui->irisSourcesLayout->addLayout(profileActions);
    profileActions->addWidget(ui->irisAddSource);
    profileActions->addStretch();
    ui->irisProfilesLayout->addWidget(profileTable, 1);
    auto *settingsPage = new QWidget(pages);
    settingsPage->setObjectName("irisSettingsPage");
    auto *settingsOuter = new QHBoxLayout(settingsPage);
    settingsOuter->setContentsMargins(10, 8, 10, 0);
    auto *settingsContent = new QWidget(settingsPage);
    settingsContent->setMaximumWidth(960);
    settingsOuter->addStretch(1);
    settingsOuter->addStretch(1);
    auto *settingsLayout = new QVBoxLayout(settingsContent);
    settingsLayout->setContentsMargins(0, 0, 0, 0);
    settingsLayout->setSpacing(10);

    auto *dashboard = new QFrame(home);
    dashboard->setObjectName("irisDashboard");
    dashboard->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto *dashboardLayout = new QVBoxLayout(dashboard);
    dashboardLayout->setContentsMargins(16, 10, 12, 10);
    dashboardLayout->setSpacing(8);
    auto *entry = new QVBoxLayout;
    entry->setSpacing(3);
    auto *connectionState = new QLabel(tr("Not connected"), dashboard);
    connectionState->setObjectName("irisConnectionState");
    auto *connectionProfile = new IrisProfileTitle(tr("No profile selected"), dashboard);
    connectionProfile->setObjectName("irisConnectionProfile");
    auto *protocol = new ElidingLabel(dashboard);
    protocol->setObjectName("irisConnectionProtocol");
    protocol->setTextFormat(Qt::PlainText);
    protocol->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    entry->addWidget(connectionState);
    entry->addWidget(protocol);
    entry->addSpacing(2);
    ui->toolButton_startstop->setParent(dashboard);
    ui->toolButton_startstop->setFixedSize(ui->toolButton_startstop->sizeHint());
    auto *connectRow = new QHBoxLayout;
    connectRow->setSpacing(8);
    auto *ruDef = new QCheckBox(tr("Direct bypass"), dashboard);
    ruDef->setObjectName(QStringLiteral("irisRuDefSwitch"));
    ruDef->setToolTip(tr("Apps, domains and IPs on this list bypass the VPN. Edit the list in Iris settings. Existing rules keep priority; full custom configurations are not supported."));
    const auto syncRuDef = [ruDef] {
        const QSignalBlocker blocker(ruDef);
        ruDef->setChecked(Configs::dataManager->settingsRepo->iris_rudef_enabled);
    };
    syncRuDef();
    connect(engineEvents, &Engine::EngineEvents::settingsChanged, ruDef, [syncRuDef](const QStringList &) { syncRuDef(); });
    connect(connection(), &Engine::ConnectionManager::connectionStateChanged, ruDef, [ruDef](Engine::ConnectionState state) {
        ruDef->setEnabled(state != Engine::ConnectionState::Connecting && state != Engine::ConnectionState::Stopping);
    });
    connect(ruDef, &QCheckBox::toggled, this, [this, syncRuDef](bool checked) {
        Engine::SettingsService::ApplyResult result;
        const auto error = Engine::SettingsService::Update(
            [checked](Configs::SettingsValues &values) { values.iris_rudef_enabled = checked; }, {}, &result);
        syncRuDef();
        if (error) {
            MessageBoxWarning(tr("Direct bypass"), error->message);
        } else if (result.restartNeeded) {
            connection()->applyPendingRestart();
        }
    });
    connectRow->addWidget(ruDef);
    connectRow->addStretch(1);
    entry->addLayout(connectRow);
    auto *dashboardControls = new QHBoxLayout;
    dashboardControls->setSpacing(8);
    dashboardControls->addLayout(entry, 1);
    dashboardControls->addWidget(ui->toolButton_startstop, 0, Qt::AlignVCenter);
    dashboardLayout->addLayout(dashboardControls);
    dashboardLayout->addWidget(connectionProfile);
    auto *latencyPanel = new IrisLatencyPanel(home);
    auto *statusStrip = new QWidget(home);
    auto *monitor = ui->splitter;
    auto *profiles = ui->irisProfilesPane;
    ui->verticalLayout_3->removeItem(ui->horizontalLayout);
    ui->horizontalLayout->setParent(nullptr);
    // Give rate readouts their own full-width row: an extra digit no longer
    // negotiates width with the inbound endpoint or the profile list.
    auto *statusGrid = new QGridLayout;
    statusGrid->setContentsMargins(0, 0, 0, 0);
    statusGrid->setHorizontalSpacing(5);
    statusGrid->setVerticalSpacing(2);
    for (auto *label : {ui->label_running, ui->label_inbound, ui->label_speed}) {
        ui->horizontalLayout->removeWidget(label);
        label->setTextFormat(Qt::PlainText);
        label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    }
    statusGrid->addWidget(ui->label_running, 0, 0);
    statusGrid->addWidget(ui->label_inbound, 0, 1);
    statusGrid->addWidget(ui->label_speed, 1, 0, 1, 2);
    statusGrid->setColumnStretch(0, 1);
    statusGrid->setColumnStretch(1, 1);
    ui->horizontalLayout->addLayout(statusGrid);
    statusStrip->setLayout(ui->horizontalLayout);
    homeLayout->addWidget(IrisLinearLayout::attach(home, dashboard, latencyPanel, monitor, statusStrip, profiles), 1);
    ui->profilesTableView->setShowGrid(false);

    auto *settingsHero = new QFrame(settingsContent);
    settingsHero->setObjectName("irisSettingsHero");
    auto *settingsIntro = new QVBoxLayout(settingsHero);
    settingsIntro->setContentsMargins(20, 15, 20, 15);
    auto *settingsHeading = new QLabel(tr("Settings"), settingsHero);
    settingsHeading->setObjectName("irisDashboardTitle");
    settingsIntro->addWidget(settingsHeading);
    settingsLayout->addWidget(settingsHero);
    auto *settingsGrid = new IrisConnectionCard(settingsContent);
    auto *settingsCards = new QBoxLayout(QBoxLayout::TopToBottom, settingsGrid);
    settingsCards->setContentsMargins(0, 0, 0, 0);
    settingsCards->setSpacing(10);
    auto *settingsCard = new QFrame(settingsGrid);
    settingsCard->setObjectName("irisSettingsCard");
    auto *settingsMenu = new QVBoxLayout(settingsCard);
    settingsMenu->setContentsMargins(12, 8, 12, 8);
    settingsMenu->setSpacing(1);
    const auto configureSettingsButton = [](QToolButton *nav) {
        nav->setStyleSheet({}); // The old five controls each shipped their own style.
        nav->setProperty("irisNav", true);
        nav->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        nav->setIconSize(QSize(18, 18));
        nav->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        nav->setFixedHeight(42);
    };
    for (auto *nav : {ui->toolButton_preferences, ui->toolButton_routing}) {
        nav->setParent(settingsCard);
        configureSettingsButton(nav);
        settingsMenu->addWidget(nav);
    }
    auto *advancedOpen = new QToolButton(settingsCard);
    advancedOpen->setObjectName("irisAdvancedOpen");
    advancedOpen->setText(tr("Advanced"));
    advancedOpen->setIcon(ThemedIcon(QStringLiteral("settings")));
    advancedOpen->setToolTip(tr("Network modes, tests, diagnostics and tools"));
    configureSettingsButton(advancedOpen);
    settingsMenu->addWidget(advancedOpen);
    ui->toolButton_preferences->setText(tr("General and appearance"));
    settingsCards->addWidget(settingsCard, 1);

    auto *modesCard = new QFrame(settingsGrid);
    modesCard->setObjectName("irisSettingsCard");
    auto *modes = new QVBoxLayout(modesCard);
    modes->setContentsMargins(14, 10, 14, 10);
    modes->setSpacing(7);
    auto *modesTitle = new QLabel(tr("Connection modes"), modesCard);
    modesTitle->setObjectName("irisSectionTitle");
    modes->addWidget(modesTitle);
    auto *toggles = new QHBoxLayout;
    toggles->setSpacing(24);
    toggles->addWidget(ui->checkBox_VPN);
    toggles->addWidget(ui->checkBox_SystemProxy);
    toggles->addStretch();
    modes->addLayout(toggles);
    auto *settingsStack = new QStackedWidget(settingsPage);
    settingsContent->setParent(settingsStack);
    settingsOuter->insertWidget(1, settingsStack, 7);
    settingsStack->setMaximumWidth(960);
    settingsStack->addWidget(settingsContent);
    settingsLayout->addWidget(settingsGrid);
    settingsLayout->addStretch();

    auto *advancedScroll = new QScrollArea(settingsStack);
    advancedScroll->setFrameShape(QFrame::NoFrame);
    advancedScroll->setWidgetResizable(true);
    auto *advancedPage = new QWidget;
    advancedPage->setObjectName("irisAdvancedSettings");
    auto *advancedLayout = new QVBoxLayout(advancedPage);
    advancedLayout->setContentsMargins(8, 12, 8, 12);
    advancedLayout->setSpacing(10);
    auto *backSettings = new QToolButton(advancedPage);
    backSettings->setObjectName("irisTableAction");
    backSettings->setText(tr("Back to settings"));
    advancedLayout->addWidget(backSettings, 0, Qt::AlignLeft);
    auto *advancedTitle = new QLabel(tr("Advanced"), advancedPage);
    advancedTitle->setObjectName("irisDashboardTitle");
    advancedLayout->addWidget(advancedTitle);
    advancedLayout->addWidget(modesCard);
    auto *advancedCard = new QFrame(advancedPage);
    advancedCard->setObjectName("irisAdvancedActions");
    auto *advancedMenu = new QVBoxLayout(advancedCard);
    advancedMenu->setContentsMargins(12, 8, 12, 8);
    advancedMenu->setSpacing(1);
    for (auto *nav : {ui->toolButton_program, ui->toolButton_testing, ui->toolButton_tools}) {
        nav->setParent(advancedCard);
        configureSettingsButton(nav);
        advancedMenu->addWidget(nav);
    }
    advancedLayout->addWidget(advancedCard);
    advancedLayout->addStretch();
    advancedScroll->setWidget(advancedPage);
    settingsStack->addWidget(advancedScroll);
    connect(advancedOpen, &QToolButton::clicked, settingsStack, [settingsStack, advancedScroll, backSettings] {
        settingsStack->setCurrentWidget(advancedScroll);
        backSettings->setFocus(Qt::OtherFocusReason);
    });
    connect(backSettings, &QToolButton::clicked, settingsStack, [settingsStack, settingsContent, advancedOpen] {
        settingsStack->setCurrentWidget(settingsContent);
        advancedOpen->setFocus(Qt::OtherFocusReason);
    });
    ui->data_view->setMaximumHeight(74);
    ui->data_view->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    settingsLayout->insertWidget(2, ui->data_view);

    auto *oldToolbar = ui->horizontalLayout_2;
    ui->verticalLayout_3->removeItem(oldToolbar);
    delete oldToolbar;
    ui->horizontalLayout_2 = nullptr;

    auto *sourcesPage = new QWidget(pages);
    auto *sourcesLayout = new QHBoxLayout(sourcesPage);
    sourcesLayout->setContentsMargins(10, 8, 10, 0);
    profileSidebar->setMaximumWidth(840);
    sourcesLayout->addStretch(1);
    sourcesLayout->addWidget(profileSidebar, 9);
    sourcesLayout->addStretch(1);
    ui->irisSourcesTitle->setText(tr("Subscriptions and groups"));
    ui->irisSourcesTitle->setObjectName("irisDashboardTitle");

    auto *irisPage = new QWidget(pages);
    auto *irisPageLayout = new QVBoxLayout(irisPage);
    irisPageLayout->setContentsMargins(0, 0, 0, 0);
    auto *irisScroll = new QScrollArea(irisPage);
    irisScroll->setObjectName(QStringLiteral("irisSettingsScroll"));
    irisScroll->setWidgetResizable(true);
    irisScroll->setFrameShape(QFrame::NoFrame);
    irisScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    irisPageLayout->addWidget(irisScroll);
    auto *irisContent = new QWidget;
    auto *irisCenter = new QHBoxLayout(irisContent);
    irisCenter->setContentsMargins(16, 14, 16, 16);
    irisCenter->addStretch(1);
    auto *irisBody = new QWidget(irisContent);
    irisBody->setMaximumWidth(810);
    irisCenter->addWidget(irisBody, 10);
    irisCenter->addStretch(1);
    auto *irisLayout = new QVBoxLayout(irisBody);
    irisLayout->setContentsMargins(0, 0, 0, 0);
    irisLayout->setSpacing(12);
    auto *irisTitle = new QLabel(tr("Iris settings"), irisBody);
    irisTitle->setObjectName("irisDashboardTitle");
    irisLayout->addWidget(irisTitle);
    const auto addSection = [irisBody, irisLayout](const QString &title, const QString &description) {
        auto *section = new QFrame(irisBody);
        section->setObjectName(QStringLiteral("irisSettingsCard"));
        auto *content = new QVBoxLayout(section);
        content->setContentsMargins(16, 13, 16, 13);
        content->setSpacing(7);
        auto *heading = new QLabel(title, section);
        heading->setStyleSheet(QStringLiteral("font-weight: 700; font-size: 15px;"));
        content->addWidget(heading);
        if (!description.isEmpty()) {
            auto *caption = new QLabel(description, section);
            caption->setWordWrap(true);
            caption->setObjectName(QStringLiteral("irisSectionHint"));
            content->addWidget(caption);
        }
        irisLayout->addWidget(section);
        return content;
    };
    auto *irisOptions = addSection(tr("Appearance"), tr("Set the desktop accent and choose what appears on Home."));
    auto *irisCard = irisOptions->parentWidget();
    auto *displayForm = new QFormLayout;
    displayForm->setRowWrapPolicy(QFormLayout::WrapLongRows);
    displayForm->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);
    irisOptions->addLayout(displayForm);
    auto *themePicker = new QComboBox(irisCard);
    themePicker->setObjectName(QStringLiteral("irisThemePicker"));
    themePicker->setAccessibleName(tr("Theme"));
    IrisThemeChoices::populate(themePicker);
    const auto syncTheme = [themePicker] {
        const QSignalBlocker blocker(themePicker);
        themePicker->setCurrentIndex(themePicker->findData(Configs::dataManager->settingsRepo->theme));
    };
    syncTheme();
    displayForm->addRow(tr("Theme"), themePicker);
    connect(engineEvents, &Engine::EngineEvents::settingsChanged, themePicker, [syncTheme] { syncTheme(); });
    connect(themePicker, &QComboBox::activated, this, [this, themePicker, syncTheme](int index) {
        const QString selected = themePicker->itemData(index).toString();
        if (const auto error = Engine::SettingsService::Update(
                [selected](Configs::SettingsValues &settings) { settings.theme = selected; })) {
            MessageBoxWarning(tr("Iris settings"), error->message);
        } else {
            themeManager()->ApplyTheme(selected);
        }
        syncTheme();
    });

    auto *scalePicker = new QComboBox(irisCard);
    scalePicker->setObjectName(QStringLiteral("irisScalePicker"));
    scalePicker->setAccessibleName(tr("Interface scale"));
    for (int value : IrisDisplayScale::steps)
        scalePicker->addItem(value == 100 ? tr("100% (system default)") : QStringLiteral("%1%").arg(value), value);
    scalePicker->setCurrentIndex(scalePicker->findData(IrisDisplayScale::read()));
    displayForm->addRow(tr("Interface scale"), scalePicker);
    auto *scaleHint = new QLabel(irisCard);
    scaleHint->setObjectName(QStringLiteral("irisScaleHint"));
    scaleHint->setWordWrap(true);
    const auto syncScale = [scalePicker, scaleHint] {
        scaleHint->setText(scalePicker->currentData().toInt() == IrisDisplayScale::startupPercent
            ? tr("Scales the entire app relative to your system display settings.")
            : tr("Saved. Quit Iris completely and reopen it to apply the new scale."));
    };
    irisOptions->addWidget(scaleHint);
    syncScale();
    connect(scalePicker, &QComboBox::activated, this, [this, scalePicker, syncScale](int index) {
        if (!IrisDisplayScale::write(scalePicker->itemData(index).toInt())) {
            MessageBoxWarning(tr("Iris settings"), tr("Could not save the interface scale."));
            scalePicker->setCurrentIndex(scalePicker->findData(IrisDisplayScale::read()));
        }
        syncScale();
    });
    auto *cardModeLabel = new QLabel(tr("Profile card layout"), irisCard);
    auto *cardModePicker = new QComboBox(irisCard);
    cardModePicker->setObjectName(QStringLiteral("irisProfileCardMode"));
    cardModeLabel->setBuddy(cardModePicker);
    cardModePicker->setAccessibleName(cardModeLabel->text());
    cardModePicker->addItem(tr("Compact"), int(IrisProfileCards::Mode::Compact));
    cardModePicker->addItem(tr("Detailed"), int(IrisProfileCards::Mode::Detailed));
    cardModePicker->addItem(tr("Tiles"), int(IrisProfileCards::Mode::Tiles));
    auto *cardModeHint = new QLabel(irisCard);
    cardModeHint->setObjectName(QStringLiteral("irisSectionHint"));
    cardModeHint->setWordWrap(true);
    const auto updateCardModeHint = [cardModeHint](IrisProfileCards::Mode mode) {
        using IrisProfileCards::Mode;
        cardModeHint->setText(mode == Mode::Tiles ? tr("Square cards in an adaptive grid.")
                            : mode == Mode::Detailed ? tr("More room for the address, protocol and group.")
                            : tr("A dense list with the name, address and latency."));
    };
    const auto cardModeSettingsPath = QDir(Configs::GetBasePath()).filePath(QStringLiteral("iris-profile-cards.ini"));
    QSettings cardModeSettings(cardModeSettingsPath, QSettings::IniFormat);
    const auto initialCardMode = IrisProfileCards::loadMode(cardModeSettings);
    cardModePicker->setCurrentIndex(cardModePicker->findData(int(initialCardMode)));
    updateCardModeHint(initialCardMode);
    auto *cardModeRow = new QHBoxLayout;
    cardModeRow->addWidget(cardModeLabel);
    cardModeRow->addWidget(cardModePicker);
    cardModeRow->addStretch(1);
    irisOptions->addLayout(cardModeRow);
    irisOptions->addWidget(cardModeHint);
    auto *accentLabel = new QLabel(tr("Accent color"), irisCard);
    auto *accentPicker = new QComboBox(irisCard);
    accentPicker->setObjectName(QStringLiteral("irisAccentPicker"));
    accentPicker->setAccessibleName(accentLabel->text());
    accentLabel->setBuddy(accentPicker);
    const QHash<QString, QString> accentNames{
        {QStringLiteral("iris"), tr("Iris purple")}, {QStringLiteral("blue"), tr("Sky blue")},
        {QStringLiteral("teal"), tr("Teal")}, {QStringLiteral("rose"), tr("Rose")},
        {QStringLiteral("amber"), tr("Amber")},
    };
    for (const auto &key : ThemeManager::IrisAccentKeys()) accentPicker->addItem(accentNames.value(key, key), key);
    auto *resetAccent = new QToolButton(irisCard);
    resetAccent->setObjectName(QStringLiteral("irisResetAccent"));
    resetAccent->setText(tr("Reset accent"));
    resetAccent->setFocusPolicy(Qt::StrongFocus);
    auto *accentRow = new QHBoxLayout;
    accentRow->addWidget(accentLabel);
    accentRow->addWidget(accentPicker);
    accentRow->addWidget(resetAccent);
    accentRow->addStretch(1);
    irisOptions->addLayout(accentRow);
    auto *accentExample = new QLabel(tr("Selected profile preview"), irisCard);
    accentExample->setObjectName(QStringLiteral("irisAccentPreview"));
    irisOptions->addWidget(accentExample, 0, Qt::AlignLeft);
    const auto syncAccentPicker = [accentPicker, resetAccent, accentExample] {
        auto *manager = themeManager();
        const QSignalBlocker blocker(accentPicker);
        const auto accent = manager->GetIrisAccent();
        for (int i = 0; i < accentPicker->count(); ++i) {
            QPixmap swatch(16, 16);
            swatch.fill(Qt::transparent);
            QPainter painter(&swatch);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(Qt::NoPen);
            painter.setBrush(manager->IrisAccentPreview(accentPicker->itemData(i).toString()));
            painter.drawRoundedRect(QRectF(1, 1, 14, 14), 4, 4);
            painter.end();
            accentPicker->setItemIcon(i, QIcon(swatch));
        }
        accentPicker->setCurrentIndex(accentPicker->findData(accent));
        resetAccent->setEnabled(accent != QStringLiteral("iris"));
        const auto color = manager->IrisAccentPreview(accent).name();
        accentExample->setStyleSheet(QStringLiteral(
            "background: palette(highlight); color: palette(window-text); border-left: 3px solid %1;"
            "border-radius: 4px; padding: 7px 10px; font-weight: 650;").arg(color));
    };
    syncAccentPicker();
    connect(themeManager(), &ThemeManager::themeChanged, accentPicker, syncAccentPicker);
    const auto updateAccent = [this, syncAccentPicker](const QString &key) {
        if (!themeManager()->SetIrisAccent(key)) MessageBoxWarning(tr("Iris settings"), tr("Could not save the accent color."));
        syncAccentPicker();
    };
    connect(accentPicker, &QComboBox::currentIndexChanged, this, [accentPicker, updateAccent](int) {
        updateAccent(accentPicker->currentData().toString());
    });
    connect(resetAccent, &QToolButton::clicked, this, [updateAccent] { updateAccent(QStringLiteral("iris")); });

    const auto addIrisOption = [this, engineEvents](QVBoxLayout *section, const QString &title, bool Configs::SettingsValues::*field) {
        auto *box = new QCheckBox(title, section->parentWidget());
        box->setProperty("irisOption", true);
        const auto sync = [box, field] {
            const QSignalBlocker block(box);
            box->setChecked((*Configs::dataManager->settingsRepo).*field);
        };
        sync();
        connect(engineEvents, &Engine::EngineEvents::settingsChanged, box, [sync] { sync(); });
        connect(box, &QCheckBox::toggled, this, [this, field, sync](bool enabled) {
            if (const auto error = Engine::SettingsService::Update(
                [field, enabled](Configs::SettingsValues &values) { values.*field = enabled; })) {
                MessageBoxWarning(tr("Iris settings"), error->message);
            }
            sync();
        });
        section->addWidget(box);
        return box;
    };
    addIrisOption(irisOptions, tr("Show connections on Home"), &Configs::SettingsValues::iris_show_connections);
    addIrisOption(irisOptions, tr("Show traffic graph on Home"), &Configs::SettingsValues::iris_show_traffic);
    auto *connectionOptions = addSection(tr("Connection"), tr("Choose what the main connection button manages."));
    auto *directOptions = addSection(tr("Direct bypass"), {});
    auto *routingOption = new QCheckBox(tr("Enable direct bypass"), directOptions->parentWidget());
    routingOption->setProperty("irisOption", true);
    routingOption->setToolTip(ruDef->toolTip());
    const auto syncRouting = [routingOption] {
        const QSignalBlocker block(routingOption);
        routingOption->setChecked(Configs::dataManager->settingsRepo->iris_rudef_enabled);
    };
    syncRouting();
    connect(engineEvents, &Engine::EngineEvents::settingsChanged, routingOption, [syncRouting] { syncRouting(); });
    connect(ruDef, &QCheckBox::toggled, routingOption, [syncRouting] { syncRouting(); });
    connect(connection(), &Engine::ConnectionManager::connectionStateChanged, routingOption, [routingOption](ConnectionState state) {
        routingOption->setEnabled(state != ConnectionState::Connecting && state != ConnectionState::Stopping);
    });
    connect(routingOption, &QCheckBox::toggled, ruDef, [ruDef, syncRouting](bool enabled) {
        ruDef->setChecked(enabled);
        syncRouting();
    });
    directOptions->addWidget(routingOption);
    auto *directHint = new QLabel(tr("Applications, domains and IPs on this list bypass the VPN. Existing routing rules take priority."),
                                  directOptions->parentWidget());
    directHint->setObjectName(QStringLiteral("irisSectionHint"));
    directHint->setWordWrap(true);
    directOptions->addWidget(directHint);
    auto *editDirect = new QPushButton(tr("Edit bypass rules…"), directOptions->parentWidget());
    editDirect->setObjectName(QStringLiteral("irisEditDirectBypass"));
    directOptions->addWidget(editDirect, 0, Qt::AlignLeft);
    auto *lookup = new QPushButton(tr("Check a site's route…"), directOptions->parentWidget());
    lookup->setObjectName(QStringLiteral("irisDirectRouteLookup"));
    lookup->setToolTip(tr("Look up the matching rule. This does not measure latency or open the site."));
    directOptions->addWidget(lookup, 0, Qt::AlignLeft);
    connect(lookup, &QPushButton::clicked, ui->actionRule_Tester, &QAction::trigger);
    connect(editDirect, &QPushButton::clicked, this, [this] {
        auto *repo = Configs::dataManager->settingsRepo.get();
        const Configs::SettingsValues snapshot = *repo;
        Configs::IrisRuDef::Rules rules;
        if (const auto error = Configs::IrisRuDef::decode(snapshot.iris_rudef_rules, rules); !error.isEmpty()) {
            MessageBoxWarning(tr("Direct bypass"), error);
            return;
        }
        IrisDirectRulesEditor dialog(rules, snapshot.iris_rudef_enabled, this);
        if (dialog.exec() != QDialog::Accepted) return;
        const auto before = Configs::IrisRuDef::encode(rules);
        const auto after = Configs::IrisRuDef::encode(dialog.rules());
        if (before == after) return;
        if (repo->iris_rudef_rules != snapshot.iris_rudef_rules) {
            MessageBoxWarning(tr("Direct bypass"), tr("The bypass list changed while this editor was open. Open it again to edit the latest list."));
            return;
        }
        Engine::SettingsService::ApplyResult result;
        const auto error = Engine::SettingsService::Update(
            [after](Configs::SettingsValues &values) { values.iris_rudef_rules = after; }, {}, &result);
        if (error) MessageBoxWarning(tr("Direct bypass"), error->message);
        else if (result.restartNeeded) connection()->applyPendingRestart();
    });
    auto *autoTun = addIrisOption(connectionOptions, tr("Manage TUN with the Connect button"), &Configs::SettingsValues::iris_auto_tun);
    autoTun->setToolTip(tr("Turns TUN on for a connection started with the main button and off when that connection ends. Manual TUN is left alone."));
    auto *updatesOptions = addSection(tr("Updates"), tr("Stable releases are checked using your update preferences."));
    addIrisOption(updatesOptions, tr("Include beta and pre-release updates"), &Configs::SettingsValues::iris_include_prereleases);
    auto *irisUpdate = new QToolButton(updatesOptions->parentWidget());
    irisUpdate->setObjectName("irisTableAction");
    irisUpdate->setDefaultAction(ui->actionCheck_For_Update);
    updatesOptions->addWidget(irisUpdate, 0, Qt::AlignLeft);
    irisLayout->addStretch(1);
    irisScroll->setWidget(irisContent);

    const auto pasteButton = [this](QWidget *parent, const char *name) {
        auto *button = new QPushButton(tr("Add from clipboard"), parent);
        button->setObjectName(QString::fromLatin1(name));
        button->setProperty("irisPrimary", true);
        button->setToolTip(tr("Add an HTTP(S) subscription link without opening a form."));
        connect(button, &QPushButton::clicked, this, [this] { pasteIrisSubscription(false); });
        return button;
    };
    homeLayout->insertWidget(0, pasteButton(home, "irisHomePasteSubscription"), 0, Qt::AlignLeft);
    ui->irisSourcesLayout->insertWidget(1, pasteButton(profileSidebar, "irisSourcesPasteSubscription"), 0, Qt::AlignLeft);
    auto *pasteShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+V")), this);
    connect(pages, &QStackedWidget::currentChanged, pasteShortcut, [pasteShortcut](int index) {
        pasteShortcut->setEnabled(index == 0 || index == 1);
    });
    connect(pasteShortcut, &QShortcut::activated, this, [this] {
        auto *focus = QApplication::focusWidget();
        if (focus && focus->window() != this) return;
        for (auto *widget = focus; widget && widget != this; widget = widget->parentWidget()) {
            if (qobject_cast<QLineEdit *>(widget) || qobject_cast<QTextEdit *>(widget) ||
                qobject_cast<QPlainTextEdit *>(widget) || qobject_cast<QAbstractSpinBox *>(widget)) return;
        }
        pasteIrisSubscription(true);
    });

    pages->addWidget(home);
    pages->addWidget(sourcesPage);
    pages->addWidget(settingsPage);
    pages->addWidget(irisPage);
    pages->addWidget(new IrisServerRoutesPage([this]{connection()->applyPendingRestart();}, pages));
    auto *navigation = new IrisNavigation(ui->centralwidget);
    navigation->setAccessibleName(tr("Main navigation"));
    navigation->addPage(0, tr("Home"));
    navigation->addPage(1, tr("Subscriptions"));
    navigation->addPage(4, tr("Server routes"));
    navigation->addGap();
    navigation->addPage(2, tr("Settings"));
    navigation->addPage(3, tr("Iris"));
    auto *chooseSource = new QToolButton(this);
    chooseSource->setObjectName("irisTableAction");
    chooseSource->setText(tr("Subscriptions"));
    connect(chooseSource, &QToolButton::clicked, this, [navigation] { navigation->setCurrentIndex(1); });
    auto *profileActionsRow = new QHBoxLayout;
    profileActionsRow->setSpacing(4);
    ui->irisProfileTableLayout->insertLayout(1, profileActionsRow);
    profileActionsRow->addWidget(chooseSource);
    auto *showSource = new QToolButton(profileSidebar);
    showSource->setObjectName("irisTableAction");
    showSource->setText(tr("Show profiles"));
    profileActions->addWidget(showSource);
    connect(showSource, &QToolButton::clicked, this, [navigation] { navigation->setCurrentIndex(0); });
    connect(navigation->group(), &QButtonGroup::idToggled, pages, [pages](int index, bool selected) {
        if (!selected || pages->currentIndex() == index) return;
        if (auto *oldPage = pages->currentWidget(); oldPage && oldPage->graphicsEffect()) oldPage->setGraphicsEffect(nullptr);
        pages->setCurrentIndex(index);
        auto *page = pages->currentWidget();
        if (!page || !page->style()->styleHint(QStyle::SH_Widget_Animate, nullptr, page)) return;
        auto *fade = new QGraphicsOpacityEffect(page);
        page->setGraphicsEffect(fade);
        auto *anim = new QPropertyAnimation(fade, "opacity", page);
        anim->setDuration(135);
        anim->setStartValue(0.9);
        anim->setEndValue(1.0);
        anim->setEasingCurve(QEasingCurve::OutCubic);
        connect(anim, &QPropertyAnimation::finished, page, [page, fade] {
            if (page->graphicsEffect() == fade) page->setGraphicsEffect(nullptr);
        });
        anim->start(QAbstractAnimation::DeleteWhenStopped);
    });
    connect(pages, &QStackedWidget::currentChanged, this, [this, pages, home, settingsPage, settingsStack, settingsContent](int) {
        if (pages->currentWidget() == settingsPage) settingsStack->setCurrentWidget(settingsContent);
        if (pages->currentWidget() == home) {
            QTimer::singleShot(0, this, [this] {
                refresh_proxy_list_column_size();
                scheduleProxyListRefresh();
            });
        }
    });
    auto *pageArea = new QWidget(ui->centralwidget);
    auto *pageRow = new QHBoxLayout(pageArea);
    pageRow->setContentsMargins(0, 0, 0, 0);
    pageRow->setSpacing(6);
    auto *railDivider = new QFrame(pageArea);
    railDivider->setObjectName("irisBottomDivider");
    railDivider->setFixedWidth(1);
    pageRow->addWidget(navigation);
    pageRow->addWidget(railDivider);
    pageRow->addWidget(pages, 1);
    auto *pageViewport = new QScrollArea(ui->centralwidget);
    pageViewport->setObjectName(QStringLiteral("irisPageViewport"));
    pageViewport->setFrameShape(QFrame::NoFrame);
    pageViewport->setWidgetResizable(true);
    pageViewport->setWidget(pageArea);
    ui->verticalLayout_3->insertWidget(0, pageViewport, 1);
    ui->verticalLayout_3->setStretch(0, 1);

    ui->stats_widget->setAutoFillBackground(false);
    for (auto *tabs : {ui->tabWidget, ui->stats_widget}) {
        auto *stack = tabs->findChild<QStackedWidget *>(QString(), Qt::FindDirectChildrenOnly);
        if (!stack) continue;
        auto *mask = new PaneMask(stack, themeManager()->paneCornerRadius());
        connect(themeManager(), &ThemeManager::themeChanged, mask, [mask] {
            mask->setRadius(themeManager()->paneCornerRadius());
        });
    }

    setupCommandPalette();
    setActionsData();
    loadShortcuts();

    if (!Configs::dataManager->settingsRepo->mainWindowGeometry.isEmpty()) {
        auto geo = DecodeB64IfValid(Configs::dataManager->settingsRepo->mainWindowGeometry);
        this->restoreGeometry(geo);
    }

    ui->splitter->restoreState(DecodeB64IfValid(Configs::dataManager->settingsRepo->splitter_state));
    if (ui->splitter->count() == 2 && ui->splitter->sizes().value(1) < 230) ui->splitter->setSizes({150, 280});
    setLogHighlighter(themeUsesDarkLog(Configs::dataManager->settingsRepo->theme));
    setupLogView();
    setupThemedIcons();
    updateLogFilterFields();
    runOnThread([=, this] {
        log_process_loop();
    }, LogThread);

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    connect(qApp->styleHints(), &QStyleHints::colorSchemeChanged, this, [=,this](const Qt::ColorScheme& scheme) {
        setLogHighlighter(scheme == Qt::ColorScheme::Dark);
        // The shown theme, not the stored one: an open settings window may be previewing another.
        themeManager()->ApplyTheme(themeManager()->current_theme, true);
    });
#endif
    connect(themeManager(), &ThemeManager::themeChanged, this, [=,this](const QString& theme){
        setLogHighlighter(themeUsesDarkLog(theme));
        applyLogBrowserFont();
        scheduleProxyListRefresh();
    });
    SetUserLogSink([=,this](const QString &log) {
        append_log(log);
        Logging::WriteUserLog(log);
    });
    Configs_network::NetworkRequestHelper::SetDownloadProgressSink([this](const DownloadProgressReport &report, bool show) {
        setDownloadReport(report, show);
        // Progress updates are throttled; the final one must land.
        UpdateDataView(!show);
    });

    if (!Configs::dataManager->settingsRepo->font.isEmpty()) {
        auto font = qApp->font();
        font.setFamily(Configs::dataManager->settingsRepo->font);
        qApp->setFont(font);
    }
    if (Configs::dataManager->settingsRepo->font_size != 0) {
        auto font = qApp->font();
        font.setPointSize(Configs::dataManager->settingsRepo->font_size);
        qApp->setFont(font);
    }

    parallelCoreCallPool->setMaxThreadCount(10);
    ui->menu_start->setShortcuts({QKeySequence(Qt::Key_Return), QKeySequence(Qt::Key_Enter)});
    connect(ui->menu_start, &QAction::triggered, this, [=,this]() { profile_start(); });
    connect(ui->menu_stop, &QAction::triggered, this, [=,this]() { profile_stop(false, false, true); });
    struct AutoTunSession {
        bool owned = false;
        quint64 starting = 0;
    };
    const auto autoTunSession = std::make_shared<AutoTunSession>();
    const auto releaseAutoTun = [this, autoTunSession] {
        if (!autoTunSession->owned || autoTunSession->starting != 0 ||
            connection()->connectionState() != ConnectionState::Idle) return;
        autoTunSession->owned = false;
        connection()->setTun(false, Engine::ModeChange{.save = false, .restart = false});
    };
    connect(connection(), &Engine::ConnectionManager::startFinished, this,
            [this, autoTunSession, releaseAutoTun](quint64 serial, int, Engine::StartOutcome outcome, const QString &) {
        if (autoTunSession->starting != serial || serial == 0) return;
        autoTunSession->starting = 0;
        if (outcome != Engine::StartOutcome::Started) QTimer::singleShot(0, this, releaseAutoTun);
    });
    connect(connection(), &Engine::ConnectionManager::connectionStateChanged, this,
            [this, releaseAutoTun](ConnectionState state) {
        if (state == ConnectionState::Idle) QTimer::singleShot(0, this, releaseAutoTun);
    });
    connect(connection(), &Engine::ConnectionManager::stopFinished, this,
            [this, releaseAutoTun](int) { QTimer::singleShot(0, this, releaseAutoTun); });
    const auto manualTun = [this, autoTunSession](bool checked) {
        autoTunSession->owned = false;
        autoTunSession->starting = 0;
        connection()->setTun(checked);
    };
    const auto connectIrisProfile = [this, autoTunSession](int id) {
        auto &settings = *Configs::dataManager->settingsRepo;
        if (!settings.iris_auto_tun || settings.spmode_vpn || id < 0 || select_mode) {
            profile_start(id);
            return;
        }
        connection()->setTun(true, Engine::ModeChange{.save = false, .restart = false});
        if (!settings.spmode_vpn) return; // Do not connect without TUN after a denied elevation or conflict.
        autoTunSession->owned = true;
        autoTunSession->starting = connection()->nextStartSerial();
        connection()->start(StartRequest{id, true, autoTunSession->starting});
    };
    connect(ui->toolButton_startstop, &QAbstractButton::clicked, this, [this, connectIrisProfile] {
        const auto state = connection()->connectionState();
        if (state == ConnectionState::Stopping) return;
        if (runningSnapshot() || state == ConnectionState::Connecting) profile_stop(false, false, true);
        else connectIrisProfile(get_profile_to_start());
    });
    ui->toolButton_startstop->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->toolButton_startstop, &QWidget::customContextMenuRequested, this, [this] { show_startstop_menu(); });
    connect(ui->tabWidget->tabBar(), &QTabBar::tabMoved, this, [=,this](int from, int to) {
        QList<int> tabOrder;
        for (int i = 0; i < ui->tabWidget->tabBar()->count(); i++) {
            tabOrder += ui->tabWidget->tabBar()->tabData(i).toInt();
        }
        Configs::dataManager->groupsRepo->SetGroupsTabOrder(tabOrder);
        on_tabWidget_currentChanged(ui->tabWidget->tabBar()->currentIndex());
    });
    // The exit lookup service can return text that looks like markup.
    ui->label_running->setTextFormat(Qt::PlainText);
    ui->label_running->installEventFilter(this);
    ui->label_inbound->installEventFilter(this);
    ui->splitter->installEventFilter(this);
    // Never from a mouse-press filter: off Windows Qt synthesizes the context-menu event after the press (#1642).
    ui->tabWidget->setContextMenuPolicy(Qt::CustomContextMenu);
    ui->tabWidget->tabBar()->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->tabWidget->tabBar(), &QWidget::customContextMenuRequested, this,
            [this](const QPoint& pos) { show_group_tab_menu(pos); });
    auto btnFilter = new QToolButton(this);
    btnFilter->setIcon(ThemedIcon(QStringLiteral("funnel")));
    btnFilter->setToolTip(QString("%1 (%2)").arg(tr("Enable Filter"), QKeySequence(QKeySequence::Find).toString(QKeySequence::NativeText)));
    btnFilter->setShortcut(QKeySequence::Find);
    btnFilter->setCheckable(true);
    // Sits inside the tab strip: an ignored right-click here would propagate to the group menu.
    btnFilter->setContextMenuPolicy(Qt::PreventContextMenu);
    connect(btnFilter, &QToolButton::toggled, static_cast<ProfilesTableFilterHeader*>(ui->profilesTableView->horizontalHeader()), &ProfilesTableFilterHeader::setFiltersVisible);
    connect(static_cast<ProfilesTableFilterHeader*>(ui->profilesTableView->horizontalHeader()), &ProfilesTableFilterHeader::closeRequested,
            btnFilter, [btnFilter] { btnFilter->setChecked(false); });
    btnFilter->setText(tr("Filter profiles"));
    btnFilter->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    auto *quickImport = new QToolButton(this);
    quickImport->setObjectName("irisTableAction");
    quickImport->setDefaultAction(ui->actionAdd_profile_from_File);
    quickImport->setToolButtonStyle(Qt::ToolButtonTextOnly);
    profileActions->insertWidget(0, quickImport);
    auto *quickSubscription = new QToolButton(this);
    quickSubscription->setObjectName("irisTableAction");
    quickSubscription->setDefaultAction(ui->menu_add_subscription);
    quickSubscription->setToolButtonStyle(Qt::ToolButtonTextOnly);
    profileActions->insertWidget(1, quickSubscription);
    btnFilter->setObjectName("irisTableAction");
    profileActionsRow->addWidget(btnFilter);
    profileActionsRow->addStretch();
    ui->tabWidget->tabBar()->hide(); // Keep page IDs, group state and the original table model.
    ui->irisAddSource->setToolButtonStyle(Qt::ToolButtonTextOnly);
    ui->irisAddSource->setDefaultAction(ui->actionAdd_New_Group);
    auto *sources = ui->irisSourceList;
    sources->setItemDelegate(new IrisRowCard(sources, [](const QModelIndex &index) {
        return IrisRowCard::Data{index.data().toString(), index.data(Qt::UserRole + 1).toString(), {}, false};
    }));
    sources->setDragDropMode(QAbstractItemView::InternalMove);
    sources->setDefaultDropAction(Qt::MoveAction);
    sources->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(sources, &QListWidget::itemSelectionChanged, this, [this, sources] {
        // Accessibility tools can select an item without changing the keyboard cursor.
        const auto selected = sources->selectedItems();
        if (selected.isEmpty()) return;
        const int index = groupId2TabIndex(selected.constFirst()->data(Qt::UserRole).toInt());
        if (index >= 0) ui->tabWidget->setCurrentIndex(index);
    });
    connect(sources, &QListWidget::itemActivated, this, [navigation](QListWidgetItem *) {
        navigation->setCurrentIndex(0);
    });
    connect(sources->model(), &QAbstractItemModel::rowsMoved, this,
            [this](const QModelIndex &, int first, int last, const QModelIndex &, int destination) {
        if (first != last) return;
        const int newIndex = destination > first ? destination - 1 : destination;
        if (newIndex != first) ui->tabWidget->tabBar()->moveTab(first, newIndex);
    });
    connect(sources, &QWidget::customContextMenuRequested, this, [this, sources](const QPoint &pos) {
        if (auto *item = sources->itemAt(pos)) {
            sources->setCurrentItem(item);
            ui->menuTesting->exec(sources->viewport()->mapToGlobal(pos));
        } else {
            QMenu menu(this);
            menu.addAction(ui->actionAdd_New_Group);
            menu.addAction(ui->menu_manage_groups);
            menu.exec(sources->viewport()->mapToGlobal(pos));
        }
    });
    RegisterHotkey(false);
    if (auto iconsDir = QDir("icons"); !iconsDir.exists()) {
        QDir().mkdir("icons") ? qDebug("created icons dir") : qDebug("Failed to create icons dir");
    }

    ui->toolButton_program->setMenu(ui->menu_program);
    ui->toolButton_preferences->setMenu(ui->menu_preferences);
    ui->toolButton_routing->setMenu(ui->menuRouting_Menu);
    ui->menuRouting_Menu->installEventFilter(this);
    ui->toolButton_testing->setMenu(ui->menuTesting);
    ui->toolButton_tools->setMenu(ui->menuTools);

    designMinimumSize = minimumSize();
    applyTopBarMetrics();
    // The .ui carries an 800×600 design minimum. Bound the initial size only
    // after replacing that floor, including fresh installs without saved geometry.
    QSize preferred = size();
    const auto lastSize = Configs::dataManager->settingsRepo->mw_size.split('x');
    if (lastSize.size() == 2) {
        const QSize saved(lastSize[0].toInt(), lastSize[1].toInt());
        if (!saved.isEmpty()) preferred = saved;
    }
    resize(preferred.boundedTo((screen()->availableGeometry().size() - QSize(16, 40)).expandedTo(QSize(240, 200))));


    ui->menubar->setVisible(false);
    ui->actionTraffic_Stats->setVisible(!Configs::dataManager->settingsRepo->disable_traffic_aggregation);
    ui->menu_open_dashboard->setVisible(Configs::dataManager->settingsRepo->core_box_api_port > 0);
    connect(ui->actionTraffic_Stats, &QAction::triggered, this, [=, this]() {
        USE_DIALOG(DialogTrafficStats)
    });
    ui->actionAuto_Selector->setVisible(false);
    connect(ui->actionAuto_Selector, &QAction::triggered, this, [=,this]() {
        if (m_autoSelectorDialog == nullptr) {
            m_autoSelectorDialog = new DialogAutoSelector(this);
            connect(m_autoSelectorDialog, &QDialog::finished, this, [this] {
                m_autoSelectorDialog->deleteLater();
                m_autoSelectorDialog = nullptr;
            });
        }
        m_autoSelectorDialog->refresh();
        m_autoSelectorDialog->show();
        m_autoSelectorDialog->raise();
        m_autoSelectorDialog->activateWindow();
    });
    connect(ui->actionCheck_For_Update, &QAction::triggered, this, [this] {
        const bool pre = Configs::dataManager->settingsRepo->iris_include_prereleases;
        runOnNewThread([this, pre] { CheckUpdate(pre); });
    });
    connect(ui->actionAbout, &QAction::triggered, this, [=, this] {
        USE_DIALOG(DialogAbout)
    });
    connect(ui->actionUpdate_Rule_Sets, &QAction::triggered, this, [] {
        Engine::AssetUpdates::UpdateRuleSets([](const Engine::AssetUpdates::RuleSetResult &result) {
            if (!result.coreReachable) {
                MessageBoxWarning(tr("Update rule-sets"), result.error);
                return;
            }
            QStringList problems = result.failures;
            if (!result.error.isEmpty()) problems.prepend(result.error);
            const auto summary = tr("%n remote rule-set(s) refreshed", nullptr, result.updated);
            if (!problems.isEmpty()) {
                MessageBoxWarning(tr("Update rule-sets"), summary + "\n\n" + problems.join("\n"));
            } else {
                MessageBoxInfo(tr("Update rule-sets"), summary);
            }
        });
    });
    setupConnectionList();
    const int previousStatsTab = Configs::dataManager->settingsRepo->stats_tab;
    ui->stats_widget->setCurrentIndex(previousStatsTab == ui->stats_widget->indexOf(ui->runtime_tab)
                                    ? previousStatsTab : ui->stats_widget->indexOf(ui->Logs));
    connect(ui->stats_widget->tabBar(), &QTabBar::currentChanged, this, [=,this](int index)
    {
        Configs::dataManager->settingsRepo->stats_tab = ui->stats_widget->tabBar()->currentIndex();
        Configs::dataManager->settingsRepo->Save();
        syncConnectionViewState();
    });
    syncConnectionViewState();

    setupTrafficGraph();

    runtimeStatsWidget = new RuntimeStatsWidget(this);
    auto* runtimeScroll = new QScrollArea(this);
    runtimeScroll->setFrameShape(QFrame::NoFrame);
    runtimeScroll->setWidgetResizable(true);
    runtimeScroll->setWidget(runtimeStatsWidget);
    ui->runtime_tab->layout()->addWidget(runtimeScroll);

    auto *urlToolbar = new QHBoxLayout;
    urlToolbar->setSpacing(5);
    auto *urlTestButton = new QToolButton(profileTable);
    auto *sortPingButton = new QToolButton(profileTable);
    for (auto *button : {urlTestButton, sortPingButton}) {
        button->setObjectName("irisTableAction");
        urlToolbar->addWidget(button);
    }
    urlTestButton->setText(IrisUrlTest::tr("Test latency"));
    urlTestButton->setToolTip(IrisUrlTest::tr("Run the URL test for the current group"));
    sortPingButton->setText(IrisUrlTest::tr("Sort by latency"));
    urlToolbar->addStretch();
    ui->irisProfileTableLayout->insertLayout(1, urlToolbar);
    auto *urlPanel = new IrisUrlTest::Panel(Configs::kLatencyConnectOnly, profileTable);
    ui->irisProfileTableLayout->insertWidget(2, urlPanel);
    const auto syncUrlContext = [this, urlPanel] {
        const auto state = connection()->connectionState();
        urlPanel->setContext(Configs::dataManager->settingsRepo->current_group,
            !select_mode && state != ConnectionState::Stopping && state != ConnectionState::Connecting);
    };
    connect(ui->tabWidget, &QTabWidget::currentChanged, urlPanel, [syncUrlContext] { syncUrlContext(); });
    connect(engineEvents, &Engine::EngineEvents::groupsChanged, urlPanel, syncUrlContext);
    connect(connection(), &Engine::ConnectionManager::connectionStateChanged, urlPanel, [syncUrlContext] { syncUrlContext(); });
    connect(sortPingButton, &QToolButton::clicked, this, [this] {
        sortCurrentGroup(GroupSortAction{GroupSortMethod::ByLatency, false});
    });
    connect(urlPanel->best, &QToolButton::clicked, this, [this, urlPanel, connectIrisProfile] {
        const auto state = connection()->connectionState();
        if (urlPanel->running() || select_mode || state == ConnectionState::Stopping || state == ConnectionState::Connecting) return;
        const auto id = urlPanel->bestId();
        const auto group = Configs::dataManager->groupsRepo->CurrentGroup();
        const auto candidate = id < 0 ? nullptr : Configs::dataManager->profilesRepo->GetProfile(id);
        if (!group || group->id != urlPanel->groupId() || !candidate || candidate->gid != group->id || candidate->latency <= 0) return;
        const auto running = runningSnapshot();
        if (!running || running->id != id) connectIrisProfile(id);
    });
    connect(urlPanel->stop, &QToolButton::clicked, this, [this, urlPanel] {
        if (!urlPanel->running()) return;
        urlPanel->stopping();
        runOnNewThread([runner = tests()] { runner->stop(); });
    });
    connect(urlTestButton, &QToolButton::clicked, this, [this, urlPanel, syncUrlContext] {
        const auto group = Configs::dataManager->groupsRepo->CurrentGroup();
        if (!group || urlPanel->running()) return;
        const auto selectors = Configs::dataManager->profilesRepo->GetProfileIdsByType("autoselector");
        const QSet<int> skip(selectors.begin(), selectors.end());
        QList<int> ids;
        for (int id : group->DisplayedProfiles()) if (!skip.contains(id)) ids << id;
        if (ids.isEmpty()) {
            MessageBoxWarning(IrisUrlTest::tr("URL test"), IrisUrlTest::tr("No testable profiles in this group"));
            return;
        }
        syncUrlContext();
        const auto serial = urlPanel->begin(group->id, ids);
        // The result hook uses fresh samples only and prevents auto-deleting failed profiles.
        const QPointer<IrisUrlTest::Panel> panel(urlPanel);
        const bool started = tests()->runUrlTests(ids,
            [panel, serial] { runOnUiThread([panel, serial] { if (panel) panel->finish(serial); }); }, true,
            [panel, serial](const std::shared_ptr<Configs::Profile> &profile) {
                if (panel && profile && profile->outbound) panel->accept(serial, profile->id, profile->outbound->name, profile->latency);
            });
        if (!started) urlPanel->refused(serial);
    });

    profilesTableModel = new ProfilesTableModel(this);
    // A profile fed by an IP list shows the list's first entry, which any list change can move.
    const auto refreshEffectiveAddresses = [this] {
        profilesTableModel->invalidateAddresses();
    };
    connect(Scanner::IpListUpdater::instance(), &Scanner::IpListUpdater::listsChanged, this, refreshEffectiveAddresses,
            Qt::QueuedConnection);
    connect(Scanner::IpListUpdater::instance(), &Scanner::IpListUpdater::listUpdated, this, refreshEffectiveAddresses,
            Qt::QueuedConnection);
    profilesFilterModel = new ProfilesFilterProxyModel(this);
    profilesFilterModel->setSourceModel(profilesTableModel);
    ui->profilesTableView->setModel(profilesFilterModel);
    auto *profileCards = new IrisProfileCardView(profileTable);
    const auto retestingProfile = std::make_shared<int>(-1);
    profileCards->setObjectName("irisProfileCards");
    profileCards->setAccessibleName(tr("Profile cards"));
    profileCards->setFrameShape(QFrame::NoFrame);
    profileCards->setModel(profilesFilterModel);
    profileCards->setModelColumn(ProfilesTableModel::ColName);
    profileCards->setSelectionModel(ui->profilesTableView->selectionModel());
    profileCards->setSelectionBehavior(QAbstractItemView::SelectRows);
    profileCards->setSelectionMode(QAbstractItemView::ExtendedSelection);
    profileCards->setSelectionBehavior(QAbstractItemView::SelectRows);
    profileCards->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    profileCards->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    for (auto *view : {static_cast<QAbstractItemView *>(profileCards),
                       static_cast<QAbstractItemView *>(ui->profilesTableView),
                       static_cast<QAbstractItemView *>(ui->connections)}) {
        view->verticalScrollBar()->setProperty("irisSlimScroll", true);
    }
    profileCards->setUniformItemSizes(true);
    auto *favoriteHeader = new QLabel(profileTable);
    favoriteHeader->setObjectName(QStringLiteral("irisFavoriteSection"));
    favoriteHeader->setTextFormat(Qt::PlainText);
    favoriteHeader->setStyleSheet(QStringLiteral(
        "font-weight: 700; color: palette(link); padding: 4px 7px; border-bottom: 1px solid palette(mid);"));
    favoriteHeader->hide();
    ui->irisProfileTableLayout->addWidget(favoriteHeader);
    const auto updateFavoriteHeader = [this, favoriteHeader] {
        int count = 0;
        for (int row = 0; row < profilesFilterModel->rowCount(); ++row) {
            if (!profilesFilterModel->index(row, 0).data(ProfilesTableModel::FavoriteRole).toBool()) break;
            ++count;
        }
        favoriteHeader->setVisible(count > 0);
        favoriteHeader->setText(tr("★ Favorites · %1").arg(count));
        favoriteHeader->setToolTip(tr("From all subscriptions. Always above the current list."));
    };
    connect(profilesFilterModel, &QAbstractItemModel::modelReset, favoriteHeader, updateFavoriteHeader);
    connect(profilesFilterModel, &QAbstractItemModel::rowsInserted, favoriteHeader, updateFavoriteHeader);
    connect(profilesFilterModel, &QAbstractItemModel::rowsRemoved, favoriteHeader, updateFavoriteHeader);
    connect(profilesFilterModel, &QAbstractItemModel::dataChanged, favoriteHeader, updateFavoriteHeader);
    auto *noProfiles = new QWidget(profileTable);
    auto *emptyLayout = new QVBoxLayout(noProfiles);
    emptyLayout->addStretch();
    auto *emptyLabel = new QLabel(tr("No profiles in this group"), noProfiles);
    emptyLabel->setAlignment(Qt::AlignCenter);
    emptyLayout->addWidget(emptyLabel);
    auto *addSubscription = new QPushButton(tr("Add subscription link"), noProfiles);
    addSubscription->setObjectName(QStringLiteral("irisEmptyAddSubscription"));
    addSubscription->setToolTip(tr("Paste the subscription URL supplied by your provider."));
    connect(addSubscription, &QPushButton::clicked, ui->menu_add_subscription, &QAction::trigger);
    emptyLayout->addWidget(addSubscription, 0, Qt::AlignHCenter);
    emptyLayout->addStretch();
    noProfiles->setObjectName("irisSectionHint");
    noProfiles->setAccessibleName(tr("No profiles in this group"));
    emptyLayout->setContentsMargins(0, 0, 0, 0);
    ui->irisProfileTableLayout->addWidget(noProfiles, 1);
    const auto updateEmptyProfiles = [this, noProfiles] {
        noProfiles->setVisible(ui->tabWidget->isHidden() && profilesFilterModel->rowCount() == 0);
    };
    connect(profilesFilterModel, &QAbstractItemModel::modelReset, noProfiles, updateEmptyProfiles);
    connect(profilesFilterModel, &QAbstractItemModel::rowsInserted, noProfiles, updateEmptyProfiles);
    connect(profilesFilterModel, &QAbstractItemModel::rowsRemoved, noProfiles, updateEmptyProfiles);
    profileCards->setCardDelegate(new IrisRowCard(profileCards, [this, profileCards, retestingProfile](const QModelIndex &index) {
        const auto name = index.siblingAtColumn(ProfilesTableModel::ColName).data().toString();
        const auto latency = index.siblingAtColumn(ProfilesTableModel::ColLatency).data().toString();
        const auto running = runningSnapshot();
        const int id = index.data(ProfilesTableModel::ProfileIdRole).toInt();
        const bool active = running && running->id == id;
        const auto profile = Configs::dataManager->profilesRepo->GetProfile(id);
        const bool testable = profile && profile->outbound && profile->type != QStringLiteral("autoselector");
        const bool busy = *retestingProfile == id;
        const bool favorite = index.data(ProfilesTableModel::FavoriteRole).toBool();
        const bool pinned = index.data(ProfilesTableModel::PinnedRole).toBool();
        const auto badge = testable ? (latency.isEmpty() ? tr("Test") : latency) : active ? tr("Connected") : latency;
        const auto titleFor = [pinned, favorite](const QString &title) {
            return pinned || favorite ? QStringLiteral("★ ") + title : title;
        };
        const auto groupText = [profile] {
            if (profile) {
                const auto group = Configs::dataManager->groupsRepo->GetGroup(profile->gid);
                if (group && !group->name.isEmpty()) return tr("Group: %1").arg(group->name.simplified());
            }
            return QString();
        };
        if (profileCards->presentation() == IrisProfileCards::Mode::Compact) {
            const auto type = index.siblingAtColumn(ProfilesTableModel::ColType).data().toString();
            const auto address = index.siblingAtColumn(ProfilesTableModel::ColAddress).data().toString();
            auto detail = type.isEmpty() ? address : address.isEmpty() ? type : type + QStringLiteral(" · ") + address;
            if (favorite) {
                const auto origin = groupText();
                if (!origin.isEmpty()) detail.prepend(origin + (detail.isEmpty() ? QString() : QStringLiteral(" · ")));
            }
            if (active && testable) detail.prepend(tr("Connected") + (detail.isEmpty() ? QString() : QStringLiteral(" · ")));
            IrisRowCard::Data row{titleFor(name.isEmpty() ? address : name), detail, badge, active, testable && !busy, busy};
            row.favorite = favorite;
            return row;
        }
        IrisRowCard::Data row{titleFor(name), {}, badge, active, testable && !busy, busy};
        row.favorite = favorite;
        if (profile && profile->outbound) {
            auto &outbound = *profile->outbound;
            const auto address = IrisProfileCards::plainAddress(outbound.GetAddress());
            if (!address.text.isEmpty())
                row.address = (address.literalIp ? tr("IP: %1") : tr("Host: %1")).arg(address.text);
            if (name.isEmpty()) row.title = titleFor(address.text.isEmpty() ? tr("Unnamed profile") : address.text);
            bool portOk = false;
            const int port = outbound.GetPort().toInt(&portOk);
            if (portOk && port > 0 && port <= 65535) row.port = tr("Port: %1").arg(port);
            auto transport = outbound.HasTransport() ? outbound.GetTransport()->type : QString();
            if (outbound.HasXrayStream()) transport = outbound.GetXrayStream()->network;
            static const QSet<QString> knownTransports{
                QStringLiteral("tcp"), QStringLiteral("raw"), QStringLiteral("ws"), QStringLiteral("grpc"),
                QStringLiteral("http"), QStringLiteral("httpupgrade"), QStringLiteral("xhttp"),
                QStringLiteral("quic"), QStringLiteral("kcp")};
            row.protocol = outbound.DisplayType();
            if (knownTransports.contains(transport)) {
                auto label = Configs::DisplayTransportName(transport);
                if (label.isEmpty()) label = QStringLiteral("TCP");
                if (!row.protocol.isEmpty()) row.protocol += QStringLiteral(" · ");
                row.protocol += label;
            }
        }
        row.group = groupText();
        if (active) row.state = tr("Connected");
        else if (favorite) row.state = tr("Favorite");
        return row;
    }, true), [this, profileCards, retestingProfile](const QModelIndex &index) {
        if (*retestingProfile >= 0) return;
        const int id = index.data(ProfilesTableModel::ProfileIdRole).toInt();
        const QPointer<IrisProfileCardView> cards(profileCards);
        *retestingProfile = id;
        profileCards->viewport()->update();
        // A nonempty result hook prevents the group auto-clean rule from deleting a profile on a manual retest.
        tests()->runUrlTests({id}, [cards, retestingProfile] {
            runOnUiThread([cards, retestingProfile] {
                *retestingProfile = -1;
                if (cards) cards->viewport()->update();
            });
        }, true, [](const std::shared_ptr<Configs::Profile> &) {});
    });
    profileCards->setPresentation(initialCardMode);
    connect(cardModePicker, &QComboBox::currentIndexChanged, profileCards,
            [this, cardModePicker, profileCards, cardModeSettingsPath, updateCardModeHint](int) {
        const auto previous = profileCards->presentation();
        const auto mode = IrisProfileCards::Mode(cardModePicker->currentData().toInt());
        QSettings store(cardModeSettingsPath, QSettings::IniFormat);
        if (!IrisProfileCards::saveMode(store, mode)) {
            const QSignalBlocker blocked(cardModePicker);
            cardModePicker->setCurrentIndex(cardModePicker->findData(int(previous)));
            MessageBoxWarning(tr("Iris settings"), tr("Could not save the profile card layout."));
            return;
        }
        profileCards->setPresentation(mode);
        updateCardModeHint(mode);
    });
    ui->irisProfileTableLayout->addWidget(profileCards, 1);
    const auto syncCards = [this, profileCards, updateEmptyProfiles] {
        profileCards->setVisible(ui->tabWidget->isHidden() && profilesFilterModel->rowCount() != 0);
        updateEmptyProfiles();
    };
    connect(profilesFilterModel, &QAbstractItemModel::modelReset, profileCards, syncCards);
    connect(profilesFilterModel, &QAbstractItemModel::rowsInserted, profileCards, syncCards);
    connect(profilesFilterModel, &QAbstractItemModel::rowsRemoved, profileCards, syncCards);
    auto *profileDisplay = new QToolButton(profileTable);
    profileDisplay->setObjectName("irisTableAction");
    profileDisplay->setText(tr("Table"));
    profileDisplay->setCheckable(true);
    profileDisplay->setToolTip(tr("Show the detailed profile table"));
    ui->irisProfileTableHeader->addWidget(profileDisplay);
    ui->tabWidget->hide();
    syncCards();
    connect(profileCards, &QListView::doubleClicked, this, [this, connectIrisProfile](const QModelIndex &index) {
        bool ok = false;
        const int id = index.data(ProfilesTableModel::ProfileIdRole).toInt(&ok);
        if (!index.isValid() || !ok || id < 0) return;
        if (select_mode) {
            finish_select_mode(id);
            return;
        }
        const auto state = connection()->connectionState();
        if (state == ConnectionState::Stopping || state == ConnectionState::Connecting) return;
        const auto running = runningSnapshot();
        if (running && running->id == id) return; // Double-clicking the active profile never disconnects it.
        connectIrisProfile(id); // Reuse the same switching and auto-TUN path as Connect to fastest.
    });
    profileCards->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(profileCards, &QListView::customContextMenuRequested, this, [this, profileCards](const QPoint &pos) {
        showProfilesMenuAt(profileCards->indexAt(pos), profileCards->viewport()->mapToGlobal(pos));
    });
    connect(profileDisplay, &QToolButton::toggled, this, [this, profileCards, btnFilter, syncCards](bool tableMode) {
        if (!tableMode) btnFilter->setChecked(false);
        ui->tabWidget->setVisible(tableMode);
        syncCards();
        auto *active = tableMode ? static_cast<QAbstractItemView *>(ui->profilesTableView)
                                 : static_cast<QAbstractItemView *>(profileCards);
        const auto index = active->currentIndex().siblingAtColumn(0);
        if (index.isValid()) active->scrollTo(index);
        if (tableMode) refresh_proxy_list_column_size();
    });
    connect(btnFilter, &QToolButton::toggled, profileDisplay, [profileDisplay](bool filtering) {
        if (filtering) profileDisplay->setChecked(true);
    });
    connect(ui->tabWidget, &QTabWidget::currentChanged, profileCards, [this, profileCards] {
        QTimer::singleShot(0, profileCards, [this, profileCards] {
            if (const auto group = Configs::dataManager->groupsRepo->CurrentGroup()) {
                const auto index = profilesFilterModel->index(group->scroll_last_profile, 0);
                if (index.isValid()) profileCards->scrollTo(index, QAbstractItemView::PositionAtTop);
            }
        });
    });
    connect(ui->profilesTableView->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] {
        refresh_startstop_button();
        refresh_action_states();
    });
    // A reset clears the selection without selectionChanged.
    connect(profilesFilterModel, &QAbstractItemModel::modelReset, this, &MainWindow::refresh_action_states);
    ui->profilesTableView->rowDropped = [this](int from, int target, bool below)
    {
        // A drop position in a filtered list says nothing about the group's real order.
        if (profilesFilterModel->hasActiveFilter()) return;
        // The favorites prefix is not part of this group's manual order.
        if (profilesTableModel->favoriteCount() > 0) return;
        const auto group = Configs::dataManager->groupsRepo->CurrentGroup();
        if (group == nullptr) return;
        const auto displayed = group->DisplayedProfiles();
        const auto rows = static_cast<int>(displayed.size());
        if (from < 0 || from >= rows || target < 0 || target > rows) return;
        // A background sort may have finished before the table received its refresh.
        if (profilesTableModel->rowCount() != rows) return;
        for (int row = 0; row < rows; ++row) {
            if (profilesTableModel->index(row, 0).data(ProfilesTableModel::ProfileIdRole).toInt() != displayed[row]) return;
        }
        const int pinnedRows = group->PinnedCount();
        const bool toPinned = target < pinnedRows;
        int to = below && target < rows ? target + 1 : target;
        if (from < to) --to;
        if (to == from && (from < pinnedRows) == toPinned) return;
        const auto move = [this, group, from, target, below] {
            if (group->MoveProfile(from, target, below) < 0) return;
            Configs::dataManager->groupsRepo->Save(group);
            refresh_proxy_list({}, true);
        };
        // Only a drop among the unpinned rows of a sorted group replaces the order saved when the sort started.
        if (!group->KeepsSorted() || toPinned) {
            move();
            return;
        }
        // Asked once the drop has returned, outside the platform's drag loop.
        QTimer::singleShot(0, this, [this, group, displayed, pins = group->pinned, sort = group->sort, move] {
            if (QMessageBox::question(this, tr("Confirmation"),
                                      tr("Changing the order will prevent you from restoring the order before sorting. Are you sure you want to change the order?"),
                                      QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
            // The dialog's event loop can deliver test results or refreshes that move the rows.
            if (group != Configs::dataManager->groupsRepo->CurrentGroup() || profilesFilterModel->hasActiveFilter()
                || group->DisplayedProfiles() != displayed || group->pinned != pins || group->sort != sort) return;
            move();
        });
    };
    connect(ui->profilesTableView->horizontalHeader(), &QHeaderView::sectionClicked, this, [this](int logicalIndex) {
        const auto group = Configs::dataManager->groupsRepo->CurrentGroup();
        const auto method = ProfilesTableModel::sortOfColumn(logicalIndex);
        if (group == nullptr || method == GroupSortMethod::Raw) return;
        GroupSortAction action{method, false};
        const bool sameColumn = ProfilesTableModel::columnOfSort(*group) == logicalIndex;
        if (logicalIndex == ProfilesTableModel::ColExitIP) group->test_sort_by = Configs::testBy::ipOut;
        else if (logicalIndex == ProfilesTableModel::ColSpeed &&
                 group->test_sort_by != Configs::testBy::dlSpeed && group->test_sort_by != Configs::testBy::ulSpeed)
            group->test_sort_by = Configs::testBy::dlSpeed;
        if (sameColumn) action.descending = !group->sort.descending;
        sortCurrentGroup(action);
    });
    connect(ui->profilesTableView->horizontalHeader(), &QHeaderView::sectionResized, this, [=, this](int, int, int) {
        auto group = Configs::dataManager->groupsRepo->CurrentGroup();
        if (m_adjustingColumns || Configs::dataManager->settingsRepo->refreshing_group || group == nullptr) return;
        const auto savedWidths = group->column_width;
        group->column_width.clear();
        auto *header = ui->profilesTableView->horizontalHeader();
        for (int i = 0; i < header->count(); i++) {
            group->column_width.push_back(header->isSectionHidden(i) ? savedWidths.value(i, 0) : header->sectionSize(i));
        }
        Configs::dataManager->groupsRepo->Save(Configs::dataManager->groupsRepo->CurrentGroup());
    });
    ui->profilesTableView->horizontalHeader()->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->profilesTableView->horizontalHeader(), &QWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        auto* header = ui->profilesTableView->horizontalHeader();
        int columnIndex = header->logicalIndexAt(pos);
        auto group = Configs::dataManager->groupsRepo->CurrentGroup();
        if (group == nullptr) return;
        const int previousSortColumn = ProfilesTableModel::columnOfSort(*group);
        // Handle utility actions here so callers never interpret their data as a sort key.
        auto execHeaderMenu = [&](QMenu& menu) -> QAction* {
            QAction *clearResults = nullptr;
            QAction *runTest = nullptr;
            std::optional<Engine::TestKind> testKind;
            QString testLabel;
            switch (columnIndex) {
                case ProfilesTableModel::ColLatency:
                    testKind = Engine::TestKind::Latency;
                    testLabel = tr("Test latency");
                    break;
                case ProfilesTableModel::ColExitIP:
                    testKind = Engine::TestKind::Ip;
                    testLabel = tr("Test exit IP");
                    break;
                case ProfilesTableModel::ColSpeed:
                    testKind = Engine::TestKind::Speed;
                    testLabel = tr("Test speed");
                    break;
                default: break;
            }
            if (testKind) {
                if (!menu.isEmpty()) menu.addSeparator();
                runTest = menu.addAction(testLabel);
                runTest->setEnabled(!tests()->isRunning() && !group->Profiles().isEmpty());
                clearResults = menu.addAction(tr("Clear results"));
                // Results still arriving from the test worker would immediately refill the column.
                clearResults->setEnabled(!tests()->isRunning());
            }
            if (!menu.isEmpty()) menu.addSeparator();
            QAction *restoreOrder = group->KeepsSorted() ? menu.addAction(tr("Restore original order")) : nullptr;
            menu.addAction(ui->actionRefresh_Column_Widths);
            menu.addSeparator();
            auto *showLabel = menu.addAction(tr("Show:"));
            showLabel->setEnabled(false);
            std::array<QAction*, ProfilesTableModel::ColumnCount> visibilityActions{};
            for (int column = 0; column < ProfilesTableModel::ColumnCount; ++column) {
                auto *action = menu.addAction(profilesTableModel->headerData(column, Qt::Horizontal).toString());
                action->setCheckable(true);
                action->setChecked(group->visible_columns & (1 << column));
                visibilityActions[column] = action;
            }
            auto* chosen = menu.exec(header->mapToGlobal(pos));
            if (chosen == nullptr) return nullptr;
            for (int column = 0; column < ProfilesTableModel::ColumnCount; ++column) {
                if (chosen != visibilityActions[column]) continue;
                if (chosen->isChecked()) group->visible_columns |= 1 << column;
                else group->visible_columns &= ~(1 << column);
                Configs::dataManager->groupsRepo->Save(group);
                if (group == Configs::dataManager->groupsRepo->CurrentGroup()) refresh_proxy_list_column_size();
                return nullptr;
            }
            if (chosen == runTest) {
                const auto profileIds = group->DisplayedProfiles();
                switch (*testKind) {
                    case Engine::TestKind::Latency: tests()->runUrlTests(profileIds); break;
                    case Engine::TestKind::Ip: tests()->runIpTests(profileIds); break;
                    case Engine::TestKind::Speed: tests()->runSpeedTests(profileIds); break;
                    case Engine::TestKind::Service: break;
                }
                return nullptr;
            }
            if (chosen == clearResults) {
                const auto profileIds = group->Profiles();
                Engine::host()->clearTestResults(profileIds, testKind);
                // The service icons share the Exit IP column.
                if (testKind == Engine::TestKind::Ip && group->show_services) {
                    Engine::host()->clearTestResults(profileIds, Engine::TestKind::Service);
                }
                return nullptr;
            }
            if (chosen == restoreOrder) {
                restoreOriginalOrder();
                return nullptr;
            }
            return chosen == ui->actionRefresh_Column_Widths ? nullptr : chosen;
        };
        // Picking a key keeps the direction of a sort already on this column.
        const auto sortColumn = [this, group, previousSortColumn](int column, bool descendingByDefault) {
            GroupSortAction action{ProfilesTableModel::sortOfColumn(column), descendingByDefault};
            if (previousSortColumn == column) action.descending = group->sort.descending;
            sortCurrentGroup(action);
        };
        if (columnIndex == ProfilesTableModel::ColType && Configs::dataManager->settingsRepo->show_config_security) {
            QMenu menu(this);
            auto* sortByLabel = menu.addAction(tr("Sort by:"));
            sortByLabel->setEnabled(false);

            struct TypeSortOption { Configs::typeBy value; QString label; };
            const QList<TypeSortOption> options = {
                { Configs::typeBy::byType, tr("Type") },
                { Configs::typeBy::bySecurity, tr("Security") },
            };
            for (const auto& opt : options) {
                auto* act = menu.addAction(opt.label);
                act->setData(static_cast<int>(opt.value));
                act->setCheckable(true);
                act->setChecked(group->type_sort_by == opt.value);
            }

            auto* chosen = execHeaderMenu(menu);
            if (chosen == nullptr || !chosen->data().isValid()) return;

            group->type_sort_by = static_cast<Configs::typeBy>(chosen->data().toInt());
            sortColumn(ProfilesTableModel::ColType, false);
            return;
        }
        if (columnIndex == ProfilesTableModel::ColExitIP) {
            QMenu menu(this);
            auto* includeLabel = menu.addAction(tr("Include:"));
            includeLabel->setEnabled(false);
            auto* actionShowServices = menu.addAction(tr("Services"));
            actionShowServices->setCheckable(true);
            actionShowServices->setChecked(group->show_services);
            if (execHeaderMenu(menu) != actionShowServices) return;

            group->show_services = actionShowServices->isChecked();
            Configs::dataManager->groupsRepo->Save(group);
            group->clearCalculatedColumnWidth();
            refresh_proxy_list();
            return;
        }
        if (columnIndex == ProfilesTableModel::ColSpeed) {
            QMenu menu(this);
            auto* sortByLabel = menu.addAction(tr("Sort by:"));
            sortByLabel->setEnabled(false);

            struct SortOption { int value; QString label; };
            QList<SortOption> options = {
                { static_cast<int>(Configs::testBy::dlSpeed), tr("Download speed") },
                { static_cast<int>(Configs::testBy::ulSpeed), tr("Upload speed") }
            };
            for (const auto& opt : options) {
                auto* act = menu.addAction(opt.label);
                act->setData(opt.value);
                act->setCheckable(true);
                act->setChecked(static_cast<int>(group->test_sort_by) == opt.value);
            }

            auto* chosen = execHeaderMenu(menu);
            if (chosen == nullptr || !chosen->data().isValid()) return;

            group->test_sort_by = static_cast<Configs::testBy>(chosen->data().toInt());
            sortColumn(ProfilesTableModel::ColSpeed, true);
            return;
        }
        if (columnIndex == ProfilesTableModel::ColTraffic) {
            QMenu menu(this);
            auto* sortByLabel = menu.addAction(tr("Sort by:"));
            sortByLabel->setEnabled(false);

            struct TrafficSortOption { int value; QString label; };
            QList<TrafficSortOption> options = {
                { 0, tr("Total") },
                { 1, tr("Downloaded") },
                { 2, tr("Uploaded") }
            };

            for (const auto& opt : options) {
                auto* act = menu.addAction(opt.label);
                act->setData(opt.value);
                act->setCheckable(true);
                act->setChecked(static_cast<int>(group->traffic_sort_by) == opt.value);
            }

            auto* chosen = execHeaderMenu(menu);
            if (chosen == nullptr || !chosen->data().isValid()) return;

            group->traffic_sort_by = static_cast<Configs::trafficBy>(chosen->data().toInt());
            sortColumn(ProfilesTableModel::ColTraffic, false);
            return;
        }
        QMenu menu(this);
        execHeaderMenu(menu);
    });
    ui->profilesTableView->verticalHeader()->setStretchLastSection(false);
    ui->profilesTableView->verticalHeader()->setDefaultSectionSize(24);
    ui->profilesTableView->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->profilesTableView->setTabKeyNavigation(false);
    ui->profilesTableView->horizontalHeader()->setResizeContentsPrecision(0);

    connect(ui->profilesTableView->verticalScrollBar(), &QScrollBar::valueChanged, ui->profilesTableView, [=, this] {
        if (!ui->profilesTableView->isVisible()) return;
        refresh_proxy_list_column_size();
    });
    ui->profilesTableView->viewport()->installEventFilter(this);

    auto *filterHeader = static_cast<ProfilesTableFilterHeader*>(ui->profilesTableView->horizontalHeader());
    filterHeader->setLastFilterColumn(Configs::dataManager->settingsRepo->last_filter_column);
    connect(filterHeader, &ProfilesTableFilterHeader::lastFilterColumnChanged, this, [](int column)
    {
        Configs::dataManager->settingsRepo->last_filter_column = column;
        Configs::dataManager->settingsRepo->Save();
    });

    m_filterRefreshDebounce = new QTimer(this);
    m_filterRefreshDebounce->setSingleShot(true);
    m_filterRefreshDebounce->setInterval(50);
    connect(m_filterRefreshDebounce, &QTimer::timeout, this, [this] { applyProfileFilters(); });

    connect(filterHeader, &ProfilesTableFilterHeader::typeFilterChanged, this, [this](const QString& currentText)
    {
       typeFilterString = currentText;
       m_filterRefreshDebounce->start();
    });
    connect(filterHeader, &ProfilesTableFilterHeader::addressFilterChanged, this, [this](const QString& currentText)
    {
       addressFilterString = currentText;
       m_filterRefreshDebounce->start();
    });
    connect(filterHeader, &ProfilesTableFilterHeader::nameFilterChanged, this, [this](const QString& currentText)
    {
       nameFilterString = currentText;
       m_filterRefreshDebounce->start();
    });
    connect(filterHeader, &ProfilesTableFilterHeader::testFilterChanged, this, [this](const QString& currentText)
    {
       testFilterString = currentText;
       m_filterRefreshDebounce->start();
    });
    connect(filterHeader, &ProfilesTableFilterHeader::focusTableRequested, this,
            [this](bool selectFirst) { focusProfilesTable(selectFirst); });

    connect(Subscription::updater(), &Subscription::GroupUpdater::asyncUpdateCallback, this, [this](int gid) {
        if (gid >= 0) updateTabToolTip(gid);
    });

    this->refresh_groups();

    tray = new TrayIcon(this);
    tray->setIcon(Icon::GetTrayIcon(Icon::TrayIconStatus::None));
    QApplication::setWindowIcon(Icon::GetTaskbarIcon(Icon::TrayIconStatus::None));
    setupTrayMenu();
    tray->setVisible(!Configs::dataManager->settingsRepo->disable_tray);
    tray->setContextMenu(trayMenu);
    connect(tray, &TrayIcon::activated, qApp, [=, this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger && getOS() != Darwin) {
            trayClickEvent();
        }
    });
    connect(tray, &TrayIcon::dockIconClicked, this, [=,this] { ActivateWindow(this); });

    syncSettingsMirrors();
    ui->actionStart_with_system->setChecked(AutoRun_IsEnabled());

    connect(ui->actionHide_window, &QAction::triggered, this, [=, this](){ HideWindow(this); });
    connect(ui->menu_open_config_folder, &QAction::triggered, this, [=,this] { QDesktopServices::openUrl(QUrl::fromLocalFile(QDir::currentPath())); });
    connect(ui->menu_open_dashboard, &QAction::triggered, this, [=,this] { OpenDashboard(); });
    connect(ui->actionRestart_Proxy, &QAction::triggered, this, [=,this] { supervisor()->resetCore(); });
    connect(ui->actionRestart_Program, &QAction::triggered, this, [=,this] { MW_dialog_message(MwMessage::RestartProgram, {}); });
    connect(ui->actionShow_window, &QAction::triggered, this, [=,this] { ActivateWindow(this); });
    connect(ui->actionRemember_last_proxy, &QAction::triggered, this, [=,this](bool checked) {
        Engine::SettingsService::Update([checked](Configs::SettingsValues &values) { values.remember_enable = checked; }, {.interactive = true});
        syncSettingsMirrors();
    });
    connect(ui->actionStart_with_system, &QAction::triggered, this, [=,this](bool checked) {
        if (QString error; !AutoRun_SetEnabled(checked, &error)) {
            MessageBoxWarning(tr("Start with system"), tr("Could not update the autostart entry:") + "\n" + error);
        }
        ui->actionStart_with_system->setChecked(AutoRun_IsEnabled());
    });
    connect(ui->actionAllow_LAN, &QAction::triggered, this, [=,this](bool checked) {
        if (Engine::IsBeingEdited(Engine::EditTarget::Settings)) {
            syncSettingsMirrors();
            MessageBoxWarning(ui->actionAllow_LAN->text(), tr("A settings window is open; close it and try again."));
            return;
        }
        const QString address = checked ? QStringLiteral("::") : QStringLiteral("127.0.0.1");
        Engine::SettingsService::Update([&address](Configs::SettingsValues &values) { values.inbound_address = address; }, {.interactive = true});
        syncSettingsMirrors();
    });
    connect(ui->checkBox_VPN, &QCheckBox::clicked, this, manualTun);
    connect(ui->checkBox_SystemProxy, &QCheckBox::clicked, this, [=,this](bool checked) { connection()->setSystemProxy(checked); });
    connect(ui->menu_spmode, &QMenu::aboutToShow, this, [=,this]() {
        ui->menu_spmode_system_proxy->setChecked(Configs::dataManager->settingsRepo->spmode_system_proxy);
        ui->menu_spmode_vpn->setChecked(Configs::dataManager->settingsRepo->spmode_vpn);
    });
    connect(ui->menu_spmode_system_proxy, &QAction::triggered, this, [=,this](bool checked) { connection()->setSystemProxy(checked); });
    connect(ui->menu_spmode_vpn, &QAction::triggered, this, manualTun);
    connect(ui->menu_qr, &QAction::triggered, this, [=,this]() { display_qr_link(false); });

    connect(ui->menu_server, &QMenu::aboutToShow, this, [=,this](){
        refresh_action_states();
        refresh_pin_action();
    });

    connect(ui->menuTesting, &QMenu::aboutToShow, this, [=,this](){
        ui->actionDelete_Group->setEnabled(Configs::dataManager->groupsRepo->GetAllGroupIds().size() > 1);
        const auto group = Configs::dataManager->groupsRepo->CurrentGroup();
        ui->menu_update_subscription->setVisible(group != nullptr && !group->url.isEmpty());
        // The command palette emits aboutToShow without opening the menu, and a hidden action's own shortcut is dead.
        QTimer::singleShot(0, this, [this] {
            if (ui->menuTesting->isHidden()) ui->menu_update_subscription->setVisible(true);
        });
    });
    connect(ui->menuTesting, &QMenu::aboutToHide, this, [this] { ui->menu_update_subscription->setVisible(true); });

    connect(ui->menuTools, &QMenu::aboutToShow, this, &MainWindow::refresh_action_states);

    connect(ui->actionAdd_New_Group, &QAction::triggered, this, [=,this]{
        auto ent = Configs::dataManager->groupsRepo->NewGroup();
        auto dialog = new DialogEditGroup(ent, this);
        int ret = dialog->exec();
        dialog->deleteLater();

        if (ret == QDialog::Accepted) {
            if (const auto error = Engine::GroupService::Add(ent)) MW_show_log(error->message);
        }
    });

    connect(ui->actionEdit_Group, &QAction::triggered, this, [=,this]{
        auto ent = Configs::dataManager->groupsRepo->CurrentGroup();
        if (ent == nullptr) return;
        auto dialog = new DialogEditGroup(ent, this);
        connect(dialog, &QDialog::finished, this, [=,this] {
            if (dialog->result() == QDialog::Accepted) {
                if (!Engine::GroupService::Save(ent, dialog->RestartNeeded())) {
                    if (dialog->RefreshNeeded()) Subscription::updater()->RefreshGroup(ent->id, nullptr, true);
                } else {
                    MessageBoxWarning(tr("Edit group"), tr("This group was deleted while you were editing it."));
                }
            }
            dialog->deleteLater();
        });
        dialog->show();
    });

    connect(ui->actionDelete_Group, &QAction::triggered, this, [=,this]{
        if (Configs::dataManager->groupsRepo->GetAllGroupIds().size() <= 1) return;
        const auto group = Configs::dataManager->groupsRepo->CurrentGroup();
        if (group == nullptr) return;
        if (QMessageBox::question(this, tr("Confirmation"), tr("Remove %1?").arg(group->name) + HopReferenceWarning(group->Profiles(), group->id)) ==
            QMessageBox::StandardButton::Yes) {
            delete_group(group->id, tr("Delete group"));
        }
    });

    connect(ui->actionUpdate_All_Subscriptions, &QAction::triggered, this, [=,this]{
        if (QMessageBox::question(this, tr("Confirmation"), tr("Update all subscriptions?")) == QMessageBox::StandardButton::Yes) {
            Subscription::updater()->RefreshAll();
        }
    });

    connect(ui->actionRefresh_Column_Widths, &QAction::triggered, this, [=, this] {
        auto ent = Configs::dataManager->groupsRepo->CurrentGroup();
        if (ent == nullptr) return;
        ent->column_width.clear();
        Configs::dataManager->groupsRepo->Save(ent);
        show_group(ent->id);
    });

    setupRoutingMenu();
    connect(ui->actionClear_Test_Result, &QAction::triggered, this, [=, this]() { clear_test_results(get_now_selected_list()); });
    connect(ui->actionUrl_Test_Selected, &QAction::triggered, this, [=,this]() {
        tests()->runUrlTests(get_now_selected_list());
    });
    connect(ui->actionUrl_Test_Group, &QAction::triggered, this, [=,this]() {
        tests()->runUrlTests(Configs::dataManager->groupsRepo->CurrentGroup()->DisplayedProfiles());
    });
    connect(ui->actionSpeedtest_Current, &QAction::triggered, this, [=,this]()
    {
        if (runningSnapshot() != nullptr)
        {
            tests()->runSpeedTests({}, true);
        }
    });
    connect(ui->actionSpeedtest_Selected, &QAction::triggered, this, [=,this]()
    {
        tests()->runSpeedTests(get_now_selected_list());
    });
    connect(ui->actionSpeedtest_Group, &QAction::triggered, this, [=,this]()
    {
        tests()->runSpeedTests(Configs::dataManager->groupsRepo->CurrentGroup()->DisplayedProfiles());
    });
    connect(ui->actionResolve_Selected_Out_IP, &QAction::triggered, this, [=,this]() {
        tests()->runIpTests(get_now_selected_list());
    });
    connect(ui->actionResolve_Out_IP, &QAction::triggered, this, [=,this]() {
        tests()->runIpTests(Configs::dataManager->groupsRepo->CurrentGroup()->DisplayedProfiles());
    });
    const auto startServiceChecks = [this](const QList<int>& ids) {
        if (ids.size() > Engine::TestRunner::kMaxServiceCheckProfiles) {
            MessageBoxWarning(tr("Service check"), tr("A service check can test up to 100 profiles at a time. Select fewer profiles."));
            return;
        }
        if (ids.size() > 20
            && QMessageBox::question(this, tr("Service check"),
                                     tr("This checks %1 profiles. Each one sends about 20 requests to the checked services. Continue?").arg(ids.size()))
                   != QMessageBox::StandardButton::Yes) {
            return;
        }
        tests()->runServiceChecks(ids);
    };
    connect(ui->actionService_Check_Selected, &QAction::triggered, this, [this, startServiceChecks] {
        startServiceChecks(get_now_selected_list());
    });
    connect(ui->actionService_Check_Group, &QAction::triggered, this, [startServiceChecks] {
        if (const auto group = Configs::dataManager->groupsRepo->CurrentGroup()) startServiceChecks(group->DisplayedProfiles());
    });
    ui->menu_stop_testing->setEnabled(false);
    // Kept on the window so Ctrl+. works while no menu holds it; the menus add it only to show it.
    addAction(ui->menu_stop_testing);
    connect(ui->menu_stop_testing, &QAction::triggered, this, [this]() {
        ui->menu_stop_testing->setEnabled(false);
        dataViewHtmlGenerator_.markTestsStopping();
        UpdateDataView(true);
        // StopTests is a blocking RPC.
        runOnNewThread([runner = tests()] { runner->stop(); });
    });
    auto set_selected_or_group = [=,this](int mode) {
        // 0=group 1=select 2=unknown(menu is hide)
        ui->menu_server->setProperty("selected_or_group", mode);
    };
    connect(ui->menu_server, &QMenu::aboutToHide, this, [=,this] {
        setTimeout([=,this] { set_selected_or_group(2); }, this, 200);
    });
    set_selected_or_group(2);
    connect(ui->menu_share_item, &QMenu::aboutToShow, this, [=,this] {
        QString name;
        auto selected = get_now_selected_list();

        ui->menu_export_config->setVisible(false);
        if (selected.isEmpty()) return;

        auto profile = Configs::dataManager->profilesRepo->GetProfile(selected.first());
        if (!profile) return;

        if (selected.count() == 1 && profile->DisplayTestResult().trimmed().isEmpty()) {
            ui->actionCopy_Test_Result->setVisible(false);
        } else {
            ui->actionCopy_Test_Result->setVisible(true);
        }

        ui->menu_export_config->setVisible(true);
    });
    connect(ui->actionCopy_Test_Result, &QAction::triggered, this, [=,this]() {
        auto ents = get_now_selected_list();
        if (ents.count() == 0 || ents.count() > 1000) return;
        auto entList = Configs::dataManager->profilesRepo->GetProfileBatch(ents);
        QString res;
        int counter = 0;
        for (auto ent : entList) {
            auto testRes = ent->DisplayTestResult();
            if (!testRes.trimmed().isEmpty()) {
                res += testRes.trimmed() + "\n";
                counter++;
            }
        }
        QApplication::clipboard()->setText(res);
        MW_show_log(QString::number(counter) + tr(" Test result(s) copied to clipboard!"));
    });
    connect(ui->actionAdd_profile_from_File, &QAction::triggered, this, [=,this]()
    {
        // QFileDialog defaults to the first filter; config files routinely carry no extension.
        const auto filters = QStringList{
            tr("All files (*)"),
            tr("Config files (*.json *.conf *.txt *.yaml *.yml *.ini *.ovpn *.xml)"),
            tr("QR code images (*.png *.jpg *.jpeg *.bmp *.gif *.webp)"),
        };
        const auto paths = NativeFileDialog::getOpenFileNames(this, tr("Select profile files"), QString(), filters.join(";;"));
        if (paths.isEmpty()) return;
        importFromFiles(paths);
    });

    connect(qApp, &QGuiApplication::commitDataRequest, this, &MainWindow::on_commitDataRequest);

    auto *statusTimer = new QTimer(this);
    // Hidden or minimized, the window is not seen, so the poll keeps only the tray current.
    connect(statusTimer, &QTimer::timeout, this, [this] {
        if (isVisible() && !isMinimized()) {
            refresh_status();
        } else {
            refresh_tray_tooltip();
            refresh_startstop_button();
        }
    });
    statusTimer->start(2000);

    m_proxyListRefreshDebounce = new QTimer(this);
    m_proxyListRefreshDebounce->setSingleShot(true);
    connect(m_proxyListRefreshDebounce, &QTimer::timeout, this, [this] { refresh_proxy_list({}, false); });

    connect(host->autoSelector(), &Engine::AutoSelectorController::statusChanged, this, [this] { refresh_auto_selector_view(); });

    auto* scanManager = Scanner::ScanManager::instance();
    connect(scanManager, &Scanner::ScanManager::progressChanged, this,
            [this](int) { refreshScannerDataView(); }, Qt::QueuedConnection);
    connect(scanManager, &Scanner::ScanManager::statusChanged, this,
            [this](int) { refreshScannerDataView(true); }, Qt::QueuedConnection);
    connect(scanManager, &Scanner::ScanManager::scansChanged, this, [this] {
        m_scannerNames.clear();
        refreshScannerDataView(true);
    }, Qt::QueuedConnection);

    if (!Configs::dataManager->settingsRepo->flag_tray) show();
    else if (tray->isVisible()) HideWindow(this);

    ui->data_view->setStyleSheet("background: transparent; border: none;");

    ui->data_view->setOpenLinks(false);
    ui->data_view->setOpenExternalLinks(false);
    connect(ui->data_view, &QTextBrowser::anchorClicked, this, [this](const QUrl& url) {
        const auto action = url.toString();
        if (action == QLatin1String(DataViewHtmlGenerator::RestartActionUrl)) {
            connection()->applyPendingRestart();
        } else if (action == QLatin1String(DataViewHtmlGenerator::DismissRestartActionUrl)) {
            connection()->clearRestartNeeded();
        } else if (action == QLatin1String(DataViewHtmlGenerator::StopTestsActionUrl)) {
            ui->menu_stop_testing->trigger();
        }
    });

    refresh_action_states();
}

MainWindow::~MainWindow() {
    if (auto *h = Engine::host()) h->detachFrontEnd();
    SetUserLogSink({});
    SetDialogMessageSink({});
    Configs_network::NetworkRequestHelper::SetDownloadProgressSink({});
    delete ui;
}

void MainWindow::setupTrafficGraph() {
    auto &settings = Configs::dataManager->settingsRepo;
    trafficChart = new LiveChart(LiveChartOptions::trafficGraph(), this);
    auto *tile = findChild<QFrame *>(QStringLiteral("irisTrafficTile"));
    (tile ? tile->layout() : ui->graph_tab->layout())->addWidget(trafficChart);
    trafficChart->setMinimumHeight(92);
    set_traffic_lines({
        {QStringLiteral("proxy"), tr("Proxy"), Stats::TrafficLineKind::Proxy},
        {QStringLiteral("direct"), tr("Direct"), Stats::TrafficLineKind::Direct},
    });

    const auto existing = [](const QStringList &keys) {
        QStringList kept;
        for (const auto &key : keys) {
            const auto parts = key.split(':');
            if (parts.size() == 2 && (parts[0] == QLatin1String("route") || parts[0] == QLatin1String("aux"))) {
                bool ok = false;
                const int id = parts[1].toInt(&ok);
                if (!ok || Configs::dataManager->profilesRepo->GetProfile(id) == nullptr) continue;
            }
            kept << key;
        }
        return kept;
    };
    settings->traffic_graph_hidden = existing(settings->traffic_graph_hidden);
    settings->traffic_graph_shown = existing(settings->traffic_graph_shown);

    LiveChartState state;
    state.hiddenRows = settings->traffic_graph_hidden;
    state.shownRows = settings->traffic_graph_shown;
    if (settings->traffic_graph_hidden_dirs & 1) state.hiddenColumns << QStringLiteral("d");
    if (settings->traffic_graph_hidden_dirs & 2) state.hiddenColumns << QStringLiteral("u");
    state.windowSeconds = settings->traffic_graph_seconds;
    state.smooth = settings->traffic_graph_smooth;
    trafficChart->setState(state);

    m_trafficGraphSaveDebounce = new QTimer(this);
    m_trafficGraphSaveDebounce->setSingleShot(true);
    m_trafficGraphSaveDebounce->setInterval(500);
    connect(m_trafficGraphSaveDebounce, &QTimer::timeout, this, [] { Configs::dataManager->settingsRepo->Save(); });
    connect(trafficChart, &LiveChart::stateChanged, this, [this] {
        const auto chartState = trafficChart->state();
        auto &repo = Configs::dataManager->settingsRepo;
        repo->traffic_graph_hidden = chartState.hiddenRows;
        repo->traffic_graph_shown = chartState.shownRows;
        repo->traffic_graph_hidden_dirs = (chartState.hiddenColumns.contains(QStringLiteral("d")) ? 1 : 0) |
                                          (chartState.hiddenColumns.contains(QStringLiteral("u")) ? 2 : 0);
        repo->traffic_graph_smooth = chartState.smooth;
        m_trafficGraphSaveDebounce->start();
    });

    m_trafficStatsChartAction = new QAction(tr("Open Traffic Statistics"), this);
    connect(m_trafficStatsChartAction, &QAction::triggered, this, [this] { ui->actionTraffic_Stats->trigger(); });
    trafficChart->addMenuAction(m_trafficStatsChartAction);
    refresh_traffic_graph_settings();
}

void MainWindow::show_traffic_graph_options() {
    if (trafficChart == nullptr) return;
    auto &settings = Configs::dataManager->settingsRepo;
    auto *dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Graph options"));

    auto *range = new QComboBox(dialog);
    for (const int minutes : {1, 2, 5, 10}) range->addItem(tr("%1 min").arg(minutes), minutes * 60);
    const int selected = range->findData(settings->traffic_graph_seconds);
    range->setCurrentIndex(selected >= 0 ? selected : 1);
    auto *extras = new QCheckBox(tr("Show other outbounds"), dialog);
    extras->setToolTip(tr("Lists route-rule and VPN outbounds; click one to draw its line."));
    extras->setChecked(settings->traffic_graph_extras);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);

    auto *form = new QFormLayout;
    form->addRow(tr("Time range"), range);
    form->addRow(extras);
    auto *layout = new QVBoxLayout(dialog);
    layout->addLayout(form);
    layout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    connect(range, &QComboBox::currentIndexChanged, this, [this, range] {
        auto state = trafficChart->state();
        state.windowSeconds = range->currentData().toInt();
        trafficChart->setState(state);
        Configs::dataManager->settingsRepo->traffic_graph_seconds = state.windowSeconds;
        m_trafficGraphSaveDebounce->start();
    });
    connect(extras, &QCheckBox::toggled, this, [this](bool on) {
        Configs::dataManager->settingsRepo->traffic_graph_extras = on;
        set_traffic_lines(m_trafficLines);
        m_trafficGraphSaveDebounce->start();
    });
    dialog->open();
}

