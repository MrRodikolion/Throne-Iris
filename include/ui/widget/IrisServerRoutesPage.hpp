#pragma once
#include "include/configs/IrisServerRoutes.h"
#include "include/database/ProfilesRepo.h"
#include "include/global/Configs.hpp"
#include "include/engine/services/SettingsService.h"
#include "include/configs/ProcessRules.h"
#include "include/ui/widget/IrisRowCard.hpp"
#include "include/ui/widget/IrisAppPicker.hpp"
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <functional>

class IrisServerRoutesPage final : public QWidget {
    Q_DECLARE_TR_FUNCTIONS(IrisServerRoutesPage)
    using Entry = IrisServerRoutes::Entry;
    QListWidget *list;
    QLabel *placeholder;
    QList<Entry> entries;
    QPushButton *reset;
    std::function<void()> restart;
    QString snapshot;
    std::function<void()> updateButtons;
    void reload(){
        snapshot=Configs::dataManager->settingsRepo->iris_server_routes;
        const auto err=IrisServerRoutes::decode(snapshot,entries);
        list->clear();
        reset->setVisible(!err.isEmpty());
        placeholder->setVisible(!err.isEmpty() || entries.isEmpty());
        list->setVisible(err.isEmpty() && !entries.isEmpty());
        if(!err.isEmpty()){ entries.clear(); addPlaceholder(err); if (updateButtons) updateButtons(); return; }
        if(entries.isEmpty()){ addPlaceholder(tr("No server rules yet. Add a rule to pin traffic to a server.")); if (updateButtons) updateButtons(); return; }
        for(const auto &e:entries){
            const auto profile=Configs::dataManager->profilesRepo->GetProfile(e.profile);
            const auto server=profile && profile->outbound ? profile->outbound->DisplayTypeAndName() : tr("Missing server");
            const auto selectors = (e.apps + e.domains + e.networks).join(QStringLiteral(", "));
            auto *item = new QListWidgetItem(QStringLiteral("%1  →  %2").arg(e.name, server), list);
            item->setData(Qt::UserRole, selectors);
            item->setToolTip(selectors);
        }
        if (updateButtons) updateButtons();
    }
    void addPlaceholder(const QString &text) {
        placeholder->setText(text);
    }
    void persist(const QList<Entry>&next,int row){
        if(snapshot!=Configs::dataManager->settingsRepo->iris_server_routes){
            reload(); QMessageBox::information(this,tr("Server routes"),tr("Rules changed elsewhere. Review them and try again.")); return;
        }
        const auto encoded=IrisServerRoutes::encode(next);
        Engine::SettingsService::ApplyResult result;
        const auto err=Engine::SettingsService::Update([&](Configs::SettingsValues &s){s.iris_server_routes=encoded;},{},&result);
        if(err){QMessageBox::warning(this,tr("Server routes"),err->message);return;}
        reload(); list->setCurrentRow(row);
        if(result.restartNeeded)restart();
    }
    void edit(int row){
        if(row>=entries.size())return;
        if(reset->isVisible())return;
        auto e=row<0?Entry{}:entries[row];
        QDialog d(this); d.setWindowTitle(tr("Server rule")); QFormLayout layout(&d);
        QLineEdit name(e.name); layout.addRow(tr("Name"),&name);
        QComboBox target; for(const auto &[id,label]:Configs::dataManager->profilesRepo->GetAllProfileIDNameMapped())
            target.addItem(label+QStringLiteral("  (#%1)").arg(id),id);
        target.setCurrentIndex(target.findData(e.profile));layout.addRow(tr("Server"),&target);
        IrisAppPicker apps(e.apps, &d);
        layout.addRow(tr("Applications"), &apps);
        QPlainTextEdit domains,ips;
        auto field=[&](QPlainTextEdit &w,const QString& label,const QStringList&values,const QString&example){
            w.setMaximumHeight(72);w.setPlainText(values.join('\n'));w.setPlaceholderText(example);layout.addRow(label,&w);};
        field(domains,tr("Domains + subdomains"),e.domains,"example.org");field(ips,tr("IP / CIDR"),e.networks,"203.0.113.42\n2001:db8::/48");
        layout.addRow(new QLabel(tr("One entry per line. A match in any list uses this server."),&d));
        QLabel error;error.setWordWrap(true);layout.addRow(&error);
        QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);layout.addRow(&buttons);
        connect(&buttons,&QDialogButtonBox::rejected,&d,&QDialog::reject);
        connect(&buttons,&QDialogButtonBox::accepted,&d,[&]{
            auto lines=[](const QPlainTextEdit&w){QStringList out; for(auto s:w.toPlainText().split('\n'))if(!s.trimmed().isEmpty())out<<s.trimmed();return out;};
            e={name.text().trimmed(),target.currentIndex()<0?-1:target.currentData().toInt(),apps.values(),lines(domains),lines(ips)};
            auto invalid=IrisServerRoutes::validate(e);if(!invalid.isEmpty()){error.setText(invalid);return;}
            for(auto &app:e.apps){const bool path=app.contains('/')||app.contains('\\');const auto spelling=Configs::ProcessRules::KnownSpelling(path?"process_path":"process_name",app);if(!spelling.isEmpty())app=spelling;}
            const auto p=Configs::dataManager->profilesRepo->GetProfile(e.profile);
            if(!p||!p->outbound||p->type=="autoselector"||(p->Custom() && p->Custom()->type==Configs::Custom::CustomFullConfig)||p->outbound->IsExtraCore()||p->outbound->IsXrayFullConfig()){
                error.setText(tr("Choose an existing fixed profile supported as a routing outbound."));return;}
            d.accept();
        });
        d.resize(640, d.sizeHint().height());
        if(d.exec()!=QDialog::Accepted)return;
        auto next=entries;if(row<0){row=next.size();next<<e;}else next[row]=e;
        persist(next,row);
    }
protected:
    void showEvent(QShowEvent*ev)override{QWidget::showEvent(ev);reload();}
public:
    explicit IrisServerRoutesPage(std::function<void()> re,QWidget *parent=nullptr):QWidget(parent),restart(std::move(re)){
        auto *layout=new QVBoxLayout(this);layout->setContentsMargins(22,16,22,14);
        layout->setSpacing(12);
        auto *title=new QLabel(tr("Server routes"),this);title->setObjectName("irisDashboardTitle");layout->addWidget(title);
        auto *hint=new QLabel(tr("Pin apps, domains or IPs to a server regardless of the main connection. Explicit routing rules and safety gates take priority, then this list (top to bottom), then Direct bypass. Only traffic entering Throne is affected; use TUN for apps that ignore the system proxy. Changes reconnect an active session."),this);
        hint->setObjectName("irisSectionHint");
        hint->setWordWrap(true);layout->addWidget(hint);
        list = new QListWidget(this);
        list->setObjectName(QStringLiteral("irisServerRouteList"));
        list->setFrameShape(QFrame::NoFrame);
        list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        list->setItemDelegate(new IrisRowCard(list, [](const QModelIndex &index) {
            return IrisRowCard::Data{index.data().toString(), index.data(Qt::UserRole).toString(), {}, false};
        }));
        list->setAccessibleName(tr("Server routes"));
        layout->addWidget(list,1);
        placeholder = new QLabel(this);
        placeholder->setWordWrap(true);
        placeholder->setObjectName("irisSectionHint");
        placeholder->setAlignment(Qt::AlignCenter);
        layout->addWidget(placeholder, 1);
        auto *bar=new QHBoxLayout;
        bar->setSpacing(6);
        layout->insertLayout(2, bar);
        auto button=[&](const QString &s,auto fn){auto*b=new QPushButton(s,this);bar->addWidget(b);connect(b,&QPushButton::clicked,this,fn);return b;};
        reset=button(tr("Clear invalid rules"),[this]{if(QMessageBox::question(this,tr("Server routes"),tr("Discard the unreadable saved list?"))==QMessageBox::Yes)persist({},-1);});reset->hide();
        auto *add = button(tr("Add rule"),[this]{edit(-1);});
        add->setProperty("irisPrimary", true);
        auto *editButton = button(tr("Edit"),[this]{if(list->currentRow()>=0)edit(list->currentRow());});
        auto *remove = button(tr("Remove"),[this]{int i=list->currentRow();if(i<0||i>=entries.size())return;auto next=entries;next.removeAt(i);persist(next,qMin(i,int(next.size())-1));});
        const auto move = [&](int n) {
            return button(n<0?tr("Move up"):tr("Move down"),[this,n]{
                int i=list->currentRow();if(i<0||i+n<0||i+n>=entries.size())return;
                auto next=entries;next.swapItemsAt(i,i+n);persist(next,i+n);
            });
        };
        auto *up = move(-1);
        auto *down = move(1);
        bar->addStretch(1);
        const auto syncActions = [this, add, editButton, remove, up, down] {
            const int row = list->currentRow();
            const bool selected = row >= 0 && row < list->count();
            add->setEnabled(reset->isHidden());
            editButton->setEnabled(selected);
            remove->setEnabled(selected);
            up->setEnabled(selected && row > 0);
            down->setEnabled(selected && row + 1 < list->count());
        };
        updateButtons = syncActions;
        connect(list, &QListWidget::currentRowChanged, this, syncActions);
        syncActions();
        bar->addStretch();connect(list,&QListWidget::itemDoubleClicked,this,[this]{edit(list->currentRow());});
    }
};
