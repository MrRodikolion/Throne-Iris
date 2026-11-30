// Standalone: c++ -std=c++20 -I. tests/iris/server-routes.cpp $(pkg-config --cflags --libs Qt6Network) -o server-routes-test
#include "include/configs/IrisServerRoutes.h"
#include <cstdio>
#define CHECK(x) do { if(!(x)){std::fprintf(stderr,"failed: %s\n",#x);return 1;} }while(0)
int main(){
    using namespace IrisServerRoutes;
    Entry test{"Work",42,{"Telegram.exe","C:\\Apps\\Editor.exe","Telegram.exe"},{"Example.COM","*.Example.org"},{"203.0.113.3","2001:db8::3/64"}};
    CHECK(validate(test).isEmpty()); CHECK(test.apps.size()==2);
    CHECK(test.domains==QStringList({"example.com","example.org"}));
    CHECK(test.networks==QStringList({"203.0.113.3/32","2001:db8::/64"}));
    auto rows=compile(test,"route-7"); CHECK(rows.size()==4);
    for(auto row:rows){ CHECK(row.toObject().value("outbound")=="route-7");CHECK(row.toObject().size()==3); }
    CHECK(rows[0].toObject().contains("process_name")); CHECK(rows[1].toObject().contains("process_path"));
    CHECK(rows[2].toObject().contains("domain_suffix")); CHECK(rows[3].toObject().contains("ip_cidr"));
    QList<Entry> entries; CHECK(decode(encode({test,test}),entries).isEmpty()); CHECK(entries.size()==2&&entries.first().profile==42);
    CHECK(!decode("{",entries).isEmpty()); CHECK(!decode("[{}]",entries).isEmpty()); CHECK(decode("",entries).isEmpty()&&entries.isEmpty());
    for(auto invalid:QStringList{"203.0.113.1/33","::1/129","bad","1.2.3.4/-1","1.2.3.4/","::1%x"}){auto e=test;e.networks={invalid};CHECK(!validate(e).isEmpty());}
    for(auto invalid:QStringList{"https://example.org","*.","bad domain","127.0.0.1"}){auto e=test;e.domains={invalid};CHECK(!validate(e).isEmpty());}
    auto e=test;e.apps.clear();e.domains.clear();e.networks.clear();CHECK(!validate(e).isEmpty());
    e=test;e.profile=-1;CHECK(!validate(e).isEmpty());
    puts("Iris server routes: PASS");
}
