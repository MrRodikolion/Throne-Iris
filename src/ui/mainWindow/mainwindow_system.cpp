#include "include/ui/mainwindow.h"
#include "NkrVersion.h"

#include <QApplication>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QThread>
#include <QUrl>
#include <mutex>
#include <optional>

#include "include/api/RPC.h"
#include "include/api/remote/Server.hpp"
#include "include/configs/generate.h"
#include "include/engine/EditLocks.h"
#include "include/engine/EngineHost.h"
#include "include/engine/Lifecycle.h"
#include "include/engine/ThreadCheck.h"
#include "include/engine/app/ExitController.h"
#include "include/engine/connection/ConnectionManager.h"
#include "include/engine/services/Dashboard.h"
#include "include/engine/services/RouteService.h"
#include "include/engine/supervisor/CoreSupervisor.h"
#include "include/global/Configs.hpp"
#include "include/global/HTTPRequestHelper.hpp"
#include "include/global/LocalNetwork.hpp"
#include "include/global/Logger.hpp"
#include "include/scanner/ScanManager.h"
#include "include/sys/KillSwitch.hpp"
#include "include/sys/SystemProxy.hpp"
#include "include/ui/mainWindow/MainWindowInternal.h"

#include "include/ui/app/dialog_update.h"
#include "include/ui/app/IrisReleaseCheck.hpp"
#include <QJsonDocument>
#include "include/ui/group/dialog_manage_groups.h"
#include "include/ui/setting/dialog_basic_settings.h"
#include "include/ui/setting/dialog_integration.h"
#include "include/ui/setting/dialog_manage_routes.h"
#include "include/ui/setting/dialog_otp_manager.h"
#include "include/ui/setting/dialog_preset_settings.h"
#include "include/ui/setting/dialog_vpn_settings.h"
#include "include/ui/setting/RawRouteItem.h"
#include "include/ui/setting/RouteItem.h"
#include "include/database/RoutesRepo.h"

#ifdef Q_OS_WIN
#include "3rdparty/WinCommander.hpp"
#include "include/sys/CoreElevation.hpp"
#include "include/sys/windows/guihelper.h"
#endif

void MainWindow::on_menu_basic_settings_triggered() {
    USE_DIALOG(DialogBasicSettings)
}

void MainWindow::on_menu_manage_groups_triggered() {
    USE_DIALOG(DialogManageGroups)
}

void MainWindow::on_menu_routing_settings_triggered() {
    if (dialog_is_using) return;
    setDialogInUse(true);
    auto dialog = new DialogManageRoutes(this);
    connect(dialog, &QDialog::finished, this, [=,this] {
        dialog->deleteLater();
        setDialogInUse(false);
    });
    dialog->show();
}

void MainWindow::openRouteProfileEditor(int routeId) {
    // Also keeps the routing dialog from saving its stale copy over this edit.
    if (dialog_is_using) return;
    const auto profile = Configs::dataManager->routesRepo->GetRouteProfile(routeId);
    if (profile == nullptr) return;
    setDialogInUse(true);

    const auto onSaved = [](const std::shared_ptr<Configs::RouteProfile>& chain) {
        if (const auto error = Engine::RouteService::Save(chain)) MW_show_log(error->message);
    };
    QDialog* editor;
    if (profile->isRaw) {
        auto* raw = new RawRouteItem(this, profile);
        connect(raw, &RawRouteItem::settingsChanged, this, onSaved);
        editor = raw;
    } else {
        auto* item = new RouteItem(this, profile);
        connect(item, &RouteItem::settingsChanged, this, onSaved);
        editor = item;
    }
    // The API must not edit what this editor saves back on OK.
    auto routeLock = std::make_shared<Engine::EditLock>(Engine::EditTarget::Routes, routeId);
    connect(editor, &QDialog::finished, this, [this, editor, routeLock]() mutable {
        routeLock.reset();
        editor->deleteLater();
        setDialogInUse(false);
    });
    editor->setWindowModality(Qt::ApplicationModal);
    editor->show();
}

void MainWindow::on_menu_vpn_settings_triggered() {
    USE_DIALOG(DialogVPNSettings)
}

void MainWindow::on_menu_preset_settings_triggered() {
    USE_DIALOG(DialogPresetSettings)
}

void MainWindow::on_menu_otp_manager_triggered() {
    USE_DIALOG(DialogOtpManager)
}

void MainWindow::on_menu_integration_settings_triggered() {
    if (dialog_is_using) return;
    setDialogInUse(true);
    auto dialog = new DialogIntegration(this, getActionsForShortcut());
    connect(dialog, &QDialog::finished, this, [=,this]
    {
        dialog->deleteLater();
        setDialogInUse(false);
    });
    dialog->show();
}

void MainWindow::saveWindowState() {
    auto* settings = Configs::dataManager->settingsRepo.get();

    settings->mainWindowGeometry = this->saveGeometry().toBase64(QByteArray::Base64Encoding);
    if (!isMaximized()) {
        auto news = QString("%1x%2").arg(size().width()).arg(size().height());
        if (settings->mw_size != news) settings->mw_size = news;
    }
    settings->splitter_state = ui->splitter->saveState().toBase64();
}

void MainWindow::on_commitDataRequest() {
    saveWindowState();
    exitController()->persistSessionState();
}

void MainWindow::on_menu_exit_triggered() {
    // A teardown already running quits on its own; a second request would cut its nested waits short.
    if (Configs::dataManager->settingsRepo->prepare_exit || exitController()->exitInProgress()) return;
    exitController()->setExitInProgress(true);
    // A request made during the teardown below may overwrite exit_reason.
    const auto reason = exit_reason;
    const bool unattended = m_exitUnattended;
    const bool restart = reason == ExitReason::Restart || reason == ExitReason::RestartWithTun ||
                         reason == ExitReason::RestartElevated;
    const auto program = QApplication::applicationFilePath();
    QStringList arguments;
    if (restart) {
        arguments = LaunchArgs_WithoutPayload(Configs::dataManager->settingsRepo->argv);
        if (arguments.length() > 0) {
            arguments.removeFirst();
            arguments.removeAll("-tray");
            arguments.removeAll("-flag_restart_tun_on");
        }
        if (reason == ExitReason::RestartWithTun) arguments << "-flag_restart_tun_on";
        if (unattended && m_exitKeepTray) arguments << "-tray";
    }

    bool relaunched = false;
#ifdef Q_OS_WIN
    if (reason == ExitReason::RestartWithTun || reason == ExitReason::RestartElevated) {
        // Asked before the teardown so a declined UAC prompt leaves this instance running; the new one waits for this pid to exit.
        const auto elevatedArguments = arguments + QStringList{QString("-wait_pid=%1").arg(QCoreApplication::applicationPid())};
        const bool launched = WinCommander::runProcessElevated(program, elevatedArguments, QApplication::applicationDirPath(), 1, false) == 0;
        if (!launched) {
            exitController()->setExitInProgress(false);
            exit_reason = ExitReason::None;
            MW_show_log(tr("Restart as administrator was cancelled, Throne keeps running"));
            return;
        }
        relaunched = true;
    }
    if (reason == ExitReason::RunUpdater && !Windows_IsInAdmin() && !Sys::CoreElevation::InstallDirWritable()) {
        // This Throne cannot replace its own files: the elevated helper starts the updater once this process has exited.
        const int code = Sys::CoreElevation::RunUpdater(Configs::GetBasePath() + "/Throne.zip", QCoreApplication::applicationPid());
        if (code != Sys::CoreElevation::HelperOk) {
            exitController()->setExitInProgress(false);
            exit_reason = ExitReason::None;
            if (code == -1) {
                MW_show_log(tr("The update was cancelled, Throne keeps running"));
            } else {
                MessageBoxWarning(QObject::tr("Update"), Sys::CoreElevation::ResultText(code));
            }
            return;
        }
        relaunched = true;
    }
#endif

    Engine::host()->shutdown(!unattended);
    if (reason == ExitReason::RunUpdater && !relaunched) {
        QDir::setCurrent(QApplication::applicationDirPath());
#ifdef Q_OS_WIN
        QFile::copy("./updater.exe", "./updater.old");
        QProcess::startDetached("./updater.old", QStringList{});
#else
        QProcess::startDetached("./updater", QStringList{});
#endif
    } else if (restart && !relaunched) {
        QDir::setCurrent(QApplication::applicationDirPath());
        // Until this process exits it holds the data dir lock and still answers on the instance socket.
        arguments << QString("-wait_pid=%1").arg(QCoreApplication::applicationPid());
        QProcess::startDetached(program, arguments);
    }
    QCoreApplication::quit();
}

void MainWindow::request_unattended_exit(ExitReason reason) {
    if (Configs::dataManager->settingsRepo->prepare_exit || exitController()->exitInProgress()) return;
    m_exitUnattended = true;
    m_exitKeepTray = isHidden();
    exit_reason = reason;
    on_menu_exit_triggered();
}

void MainWindow::toggle_system_proxy() {
    auto currentState = Configs::dataManager->settingsRepo->spmode_system_proxy;
    if (currentState) {
        connection()->setSystemProxy(false);
    } else {
        connection()->setSystemProxy(true);
    }
}

void MainWindow::toggle_tun() {
    const auto state = connection()->connectionState();
    if (state == ConnectionState::Connecting || state == ConnectionState::Stopping) return;
    connection()->setTun(!Configs::dataManager->settingsRepo->spmode_vpn);
}

bool MainWindow::StopVPNProcess() {
    supervisor()->killForPrivilegeChange();
    return true;
}

void MainWindow::show_startstop_menu() {
    if (!Configs::dataManager->settingsRepo->kill_switch) return;
    QMenu menu(this);
    connect(menu.addAction(tr("Disable kill switch")), &QAction::triggered, this, [this] { confirm_disable_kill_switch(); });
    auto *button = ui->toolButton_startstop;
    menu.exec(button->mapToGlobal(QPoint(0, button->height())));
}

void MainWindow::confirm_disable_kill_switch() {
    auto *box = new QMessageBox(QMessageBox::Warning, tr("Disable kill switch"),
                                tr("Turn off the kill switch? Traffic that does not go through Throne will no longer be blocked."),
                                QMessageBox::NoButton, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    auto *disable = box->addButton(tr("Disable kill switch"), QMessageBox::DestructiveRole);
    auto *cancel = box->addButton(QMessageBox::Cancel);
    // Cancel is the default, so a stray Enter cannot complete the two-step disable.
    box->setDefaultButton(cancel);
    box->setEscapeButton(cancel);
    connect(box, &QMessageBox::finished, this, [this, box, disable] {
        if (box->clickedButton() == disable) connection()->disableKillSwitch();
    });
    box->open();
}

namespace {

constexpr auto dashboardDownloadURL = "https://github.com/SagerNet/sing-box-dashboard/archive/refs/heads/gh-pages.zip";

} // namespace

void MainWindow::OpenDashboard() {
    const auto &settings = *Configs::dataManager->settingsRepo;
    const auto port = settings.core_box_api_port;
    if (port <= 0) {
        MessageBoxWarning(software_name, tr("The sing-box API is disabled. Set a listen port in Settings > Integration Settings > Core APIs."));
        return;
    }
    if (Engine::Lifecycle::RunningProfileId() < 0) {
        MessageBoxWarning(software_name, tr("Start a profile first; the dashboard is served by the running core."));
        return;
    }

    const auto show = [this, port] {
        Engine::Dashboard::SeedApi();
        // Fragment, not query: browsers never send it to the server.
        QUrl url(QString("http://127.0.0.1:%1/dashboard/throne.html").arg(port));
        url.setFragment(QString("secret=%1&url=127.0.0.1:%2")
                            .arg(QString::fromUtf8(QUrl::toPercentEncoding(Configs::dataManager->settingsRepo->core_box_api_secret)))
                            .arg(port),
                        QUrl::StrictMode);
        QDesktopServices::openUrl(url);
    };

    Engine::Dashboard::SeedApi();
    if (QFile::exists(QDir(Configs::apiDashboardDir).filePath("index.html"))) {
        show();
        return;
    }

    if (QMessageBox::question(this, tr("Web dashboard"),
                              tr("The dashboard is not installed yet. Download it now?"))
        != QMessageBox::StandardButton::Yes) {
        return;
    }

    runOnNewThread([=, this] {
        if (!mu_download_dashboard.tryLock()) {
            runOnUiThread([=, this] {
                MessageBoxWarning(tr("Cannot start"), tr("A dashboard download is already running"));
            });
            return;
        }
        const auto archive = QString("throne-dashboard.zip");
        auto error = NetworkRequestHelper::DownloadAsset(dashboardDownloadURL, archive, true);
        if (error.isEmpty()) {
            bool ok = false;
            error = API::defaultClient->InstallDashboard(&ok, Configs::GetBasePath() + "/" + archive,
                                                         QDir(Configs::apiDashboardDir).absolutePath());
            if (!ok && error.isEmpty()) error = tr("The core did not answer.");
        }
        QFile::remove(Configs::GetBasePath() + "/" + archive);
        mu_download_dashboard.unlock();

        runOnUiThread([=, this] {
            if (!error.isEmpty()) {
                MessageBoxWarning(tr("Failed to install the dashboard"), error);
                return;
            }
            show();
        });
    });
}

void MainWindow::CheckUpdate(bool includePre) {
    std::unique_lock guard(mu_download_update, std::try_to_lock);
    if (!guard.owns_lock()) return;
    const auto current = IrisReleaseCheck::parse(QStringLiteral(NKR_VERSION));
    if (!current) {
        runOnUiThread([this] {
            const auto open = QMessageBox::question(this, tr("Iris updates"),
                tr("This build has no release version. Open the Iris releases page instead?"));
            if (open == QMessageBox::Yes) QDesktopServices::openUrl(QUrl(IrisReleaseCheck::web));
        });
        return;
    }

    QStringList assets;
#if defined(Q_OS_WIN) && (defined(Q_PROCESSOR_X86) || defined(Q_PROCESSOR_ARM_64))
    // Iris Setup picks the matching Windows build and preserves the separate Iris data directory.
    assets << QStringLiteral("-Windows-Setup.exe") << QStringLiteral("-windows-universal-installer.exe");
#elif defined(Q_OS_LINUX) && defined(Q_PROCESSOR_X86_64)
    assets << QStringLiteral("-linux-x86_64-debian13.tar.gz") << QStringLiteral("-linux-amd64.zip");
#elif defined(Q_OS_LINUX) && defined(Q_PROCESSOR_ARM_64)
    assets << QStringLiteral("-linux-arm64-debian13.tar.gz") << QStringLiteral("-linux-arm64.zip");
#elif defined(Q_OS_MACOS) && defined(Q_PROCESSOR_ARM_64)
    assets << QStringLiteral("-macos-arm64.zip");
#elif defined(Q_OS_MACOS) && defined(Q_PROCESSOR_X86_64)
    assets << QStringLiteral("-macos-amd64.zip");
#endif
    HttpGetOptions options;
    options.strictTls = true;
    options.maxBytes = 16 * 1024 * 1024;
    options.headers = {{"Accept", "application/vnd.github+json"}};
    // Identify the updater independently of the user-configured global request header.
    options.userAgent = QStringLiteral("Throne-Iris/") + QStringLiteral(NKR_VERSION);
    std::optional<IrisReleaseCheck::Release> best;
    for (int page = 1; !assets.isEmpty(); ++page) {
        const auto resp = NetworkRequestHelper::HttpGet(
            IrisReleaseCheck::api + QStringLiteral("?per_page=100&page=%1").arg(page), options);
        const auto json = QJsonDocument::fromJson(resp.data);
        if (!resp.error.isEmpty() || resp.status != 200 || !json.isArray()) {
            const auto kind = IrisReleaseCheck::classifyFailure(resp.status,
                NetworkRequestHelper::GetHeader(resp.header, QStringLiteral("X-RateLimit-Remaining")),
                NetworkRequestHelper::GetHeader(resp.header, QStringLiteral("Retry-After")),
                json.object().value(QLatin1String("message")).toString());
            const QString why = kind == IrisReleaseCheck::Failure::RateLimited
                ? tr("GitHub is limiting update requests. Wait before trying again.")
                : kind == IrisReleaseCheck::Failure::Forbidden
                    ? tr("The release API denied this request (HTTP 403).")
                    : !resp.error.isEmpty() ? resp.error : tr("Invalid GitHub response.");
            runOnUiThread([this, why] {
                const auto open = QMessageBox::question(this, tr("Iris updates"),
                    why + QStringLiteral("\n\n") + tr("Open the official Iris releases page instead?"),
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
                if (open == QMessageBox::Yes) QDesktopServices::openUrl(QUrl(IrisReleaseCheck::web));
            });
            return;
        }
        const auto rows = json.array();
        const auto available = IrisReleaseCheck::select(rows, best ? best->version : *current, includePre, assets);
        if (available) best = available;
        if (rows.size() < 100) break;
    }
    if (!best) {
        runOnUiThread([this] { MessageBoxInfo(tr("Iris updates"), tr("No newer Iris release for this platform.")); });
        return;
    }

    runOnUiThread([this, release = *best] {
        auto *dialog = new DialogUpdate(release.tag, release.pre, release.notes, release.page, release.download,
            tr("Download the Iris package, then close Iris and install it. It will not install automatically."), this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->open();
    });
}
