#include <QClipboard>
#include <QKeyEvent>
#include <QStatusBar>
#include "include/database/GroupsRepo.h"
#include "include/ui/widget/IrisSubscriptionClipboard.hpp"
// Real desktop widgets and data store, no daemon, IPC listener or network.
// Invoke via desktop-workflow.py in a new isolated temp directory.
#include "include/ui/app/IrisDisplayScale.hpp"
#include "include/ui/app/GuiStartup.h"
#include "include/ui/mainwindow.h"
#include "include/ui/setting/ThemeManager.hpp"
#include "include/api/RPC.h"
#include "include/database/ProfilesRepo.h"
#include "include/engine/EngineHost.h"
#include "include/engine/app/Bootstrap.h"
#include "include/global/Configs.hpp"
#include "include/global/Logger.hpp"
#include "include/sys/Process.hpp"
#include "include/ui/widget/IrisRoutePresets.hpp"
#include "include/ui/widget/LiveChart.h"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QDialog>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QThread>
#include <QTimer>
#include <QToolButton>
#include <cstdio>
#include <cstdlib>
#define REQUIRE(x) do { if (!(x)) {std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);std::fflush(nullptr);std::_Exit(1);} } while(0)
template<class T> T *child(QObject *w,const char *name) {auto *p=w->findChild<T*>(name); REQUIRE(p);return p;}
void pick(QComboBox *w,int i){REQUIRE(i>=0 && i<w->count());w->setCurrentIndex(i);REQUIRE(QMetaObject::invokeMethod(w,"activated",Q_ARG(int,i)));}
void capture(QWidget *w,const QString &name) {
    const QString path=qEnvironmentVariable("IRIS_TEST_SCREENSHOTS");
    if(!path.isEmpty()) REQUIRE(w->grab().save(QDir(path).filePath(name + ".png")));
}
int main(int argc,char **argv){
    if(argc!=3||!qEnvironmentVariableIsSet("IRIS_TEST_ISOLATED")||qEnvironmentVariable("QT_QPA_PLATFORM")!="offscreen")return 2;
    const int stage=QByteArray(argv[1]).toInt();
    const QString dir=QString::fromLocal8Bit(argv[2]);
    if(!QDir::isAbsolutePath(dir)||QDir(dir).exists("config")!=(stage!=1))return 3;
    IrisDisplayScale::Startup startup; QApplication app(argc,argv);startup.restore();
    Engine::Bootstrap::SetSoftwareNames();
    const QStringList args={app.applicationFilePath(),"-appdata",dir};
    auto dd=Engine::Bootstrap::ResolveDataDir(args,QDir::current());
    Configs::SetBasePath(dd.wd.absolutePath());Engine::Bootstrap::OpenDataDir(dd,args);Engine::Bootstrap::PrepareRuntime();
    LogThread=new QThread;LogThread->start();GuiStartup::SetupIconTheme();GuiStartup::LoadTranslator(); API::defaultClient=new API::Client();
    Configs_sys::SetIsolatedChildren(true);Engine::EngineHost::create();
    auto *w=UI_InitMainWindow();w->show();app.processEvents();
    auto *repo=Configs::dataManager->settingsRepo.get();
    auto nav=[&](int n){child<QAbstractButton>(w,qPrintable(QString("irisNavigationPage%1").arg(n)))->click();app.processEvents();};
    if(stage==1){
        auto *cta=child<QPushButton>(w,"irisEmptyAddSubscription"); REQUIRE(cta->isVisible());
        QTimer::singleShot(0,[&]{auto *d=qobject_cast<QDialog*>(app.activeModalWidget());REQUIRE(d && QString(d->metaObject()->className()).contains("DialogEditGroup"));d->reject();});
        cta->click();std::puts("PASS: empty Home opens subscription editor");
        auto *chart=w->findChild<LiveChart*>();REQUIRE(chart);auto *tile=chart->parentWidget();
        auto snapshot=chart->state();
        for(int j=0;j<3;++j){
            child<QToolButton>(w,"irisExpandGraph")->click();app.processEvents();
            auto *dialog=child<QDialog>(w,"irisExpandedGraph");
            REQUIRE(dialog->isFullScreen()&&chart->window()==dialog);if(j==0)capture(dialog,"iris-graph-expanded");dialog->reject();
            QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
            REQUIRE(chart->parentWidget()==tile&&chart->state()==snapshot);
        }
        std::puts("PASS: Home graph button expands and restores same LiveChart three times");

    }
    nav(3);
    auto *t=child<QComboBox>(w,"irisThemePicker"),*s=child<QComboBox>(w,"irisScalePicker");
    REQUIRE(t->isVisible()&&s->isVisible());
    if(stage==1){
        capture(w,"iris-appearance");
        for(auto id:{"IrisLight","IrisAmoled","IrisLinear","IrisDark"}){pick(t,t->findData(id));REQUIRE(repo->theme==id && themeManager()->current_theme==id);}
        pick(s,s->findData(125));REQUIRE(IrisDisplayScale::read()==125);
        child<QPushButton>(w,"irisDirectRouteLookup")->click();app.processEvents();
        auto *service=child<QComboBox>(w,"irisRoutePreset"); auto *host=child<QLineEdit>(w,"irisLookupDomain");
        for(int i=0;i<service->count();++i){pick(service,i);REQUIRE(host->text()==service->itemData(i).toString());}
        service->window()->close();
        std::puts("PASS: all themes applied and stored, 125% saved, three lookup examples fill host");
    } else {
        REQUIRE(s->currentData().toInt()==(stage==2?125:stage==3?200:100));
        REQUIRE(themeManager()->current_theme==(stage==4?"IrisLinear":"IrisDark"));
        REQUIRE(qAbs(app.primaryScreen()->devicePixelRatio()-s->currentData().toDouble()/100)<.001);
    }
    if(stage==2){
        nav(4);
        auto *presetButton = child<QPushButton>(w,"irisRoutePresets");
        auto *menu = presetButton->menu();
        REQUIRE(menu && menu->actions().size() == 4);
        bool opened = false;
        auto menuOpened = QObject::connect(menu, &QMenu::aboutToShow, menu, [&] {
            opened = true;
            QTimer::singleShot(0, menu, &QMenu::hide);
        });
        presetButton->click();
        REQUIRE(opened);
        QObject::disconnect(menuOpened);
        bool cancel=false;
        auto edit=[&](int index,int expectedTargets,bool existing){
            QTimer::singleShot(0,[&,index,expectedTargets,existing]{
                auto *d=qobject_cast<QDialog*>(app.activeModalWidget());REQUIRE(d&&d->objectName()=="irisServerRuleEditor");
                auto *target=child<QComboBox>(d,"irisRouteServer");
                REQUIRE(target->count()==expectedTargets);REQUIRE((target->currentIndex()>=0)==existing);
                auto *ok=d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
                REQUIRE(ok->isEnabled()==(expectedTargets>0));
                if(cancel||!expectedTargets){d->reject();return;}
                if(index==1&&!existing)REQUIRE(child<QCheckBox>(d,"irisRouteFirst")->isChecked());
                target->setCurrentIndex(index%expectedTargets);
                if(index==0)capture(d,"iris-chatgpt-preset");
                ok->click();
            });menu->actions()[index]->trigger();};
        edit(0,0,false);
        for(int i=0;i<2;++i){auto p=Configs::ProfilesRepo::NewProfile("socks");p->outbound->name=QString("QA %1").arg(i);p->outbound->server="127.0.0.1";p->outbound->server_port=11900+i;REQUIRE(Configs::dataManager->profilesRepo->AddProfile(p));}
        for(int i=0;i<4;++i)edit(i,2,false);
        const auto saved=repo->iris_server_routes;QList<IrisServerRoutes::Entry> rules;
        REQUIRE(IrisServerRoutes::decode(saved,rules).isEmpty()&&rules.size()==4&&rules.first().name=="Codex"&&rules[0].profile!=rules[1].profile);
        cancel=true;edit(0,2,true);REQUIRE(repo->iris_server_routes==saved);
        nav(3);pick(s,s->findData(200));std::puts("PASS: saved and restored dark/125%; 4 presets, empty target guard, Codex first, separate servers, cancel dedup");
    }
    if(stage==3){
        QList<IrisServerRoutes::Entry> rules;REQUIRE(IrisServerRoutes::decode(repo->iris_server_routes,rules).isEmpty()&&rules.size()==4);
        auto *scroll=child<QScrollArea>(w,"irisSettingsScroll");scroll->ensureWidgetVisible(s);
        std::fprintf(stderr,"Window=%dx%d; work area=%dx%d; minimum=%dx%d\n",w->width(),w->height(),app.primaryScreen()->availableGeometry().width(),app.primaryScreen()->availableGeometry().height(),w->minimumWidth(),w->minimumHeight());
        REQUIRE(w->size().width()<=app.primaryScreen()->availableGeometry().width());
        pick(s,s->findData(100));pick(t,t->findData("IrisLinear"));
        std::puts("PASS: 200% actual screen factor, small screen, settings and route persistence, reset");
    }
    if(stage==4){
        using IrisSubscriptionClipboard::parse;
        REQUIRE(!parse("https://one.test/\nhttps://two.test/"));
        REQUIRE(!parse("https://one.test/ inline note"));
        REQUIRE(!parse("https://user:password@one.test/"));
        REQUIRE(parse("https://one.test/#Label")->name=="Label");
        REQUIRE(parse("Named\nhttps://one.test/")->name=="Named");
        REQUIRE(parse("http://one.test/")->name=="one.test");
        auto *groups=Configs::dataManager->groupsRepo.get();
        const int before=groups->GetAllGroupIds().size();
        QApplication::clipboard()->setText("QA Local subscription\nhttp://127.0.0.1:1/preset?token=fixture");
        auto tap=[&](QWidget *recipient){
            QKeyEvent press(QEvent::KeyPress,Qt::Key_V,Qt::ControlModifier);
            QApplication::sendEvent(recipient,&press);
            QKeyEvent release(QEvent::KeyRelease,Qt::Key_V,Qt::ControlModifier);
            QApplication::sendEvent(recipient,&release);app.processEvents();
        };
        nav(0);auto *homePaste=child<QPushButton>(w,"irisHomePasteSubscription");
        w->activateWindow();homePaste->setFocus();app.processEvents();
        capture(w,"iris-clipboard-home");
        tap(homePaste);
        REQUIRE(groups->GetAllGroupIds().size()==before+1);
        capture(w,"iris-clipboard-added");
        nav(1);auto *sourcePaste=child<QPushButton>(w,"irisSourcesPasteSubscription");
        REQUIRE(sourcePaste->isVisible());sourcePaste->setFocus();
        tap(sourcePaste);
        REQUIRE(groups->GetAllGroupIds().size()==before+1);
        REQUIRE(!w->statusBar()->currentMessage().isEmpty()&&!w->statusBar()->currentMessage().contains("fixture"));
        capture(w,"iris-clipboard-subscriptions");
        sourcePaste->click();REQUIRE(groups->GetAllGroupIds().size()==before+1);
        QLineEdit field(w);
        field.show();field.setFocus();tap(&field);REQUIRE(field.text().contains("fixture"));
        nav(3);QApplication::clipboard()->setText("http://127.0.0.1:1/other");
        auto *scale=child<QComboBox>(w,"irisScalePicker");
        scale->setFocus();tap(scale);REQUIRE(groups->GetAllGroupIds().size()==before+1);
        std::puts("PASS: reset at 100% / Linear, both paste controls, direct Ctrl+V, secret-free feedback, duplicate, native editor and unrelated page");
    }
    std::fflush(nullptr);std::_Exit(0);
}
