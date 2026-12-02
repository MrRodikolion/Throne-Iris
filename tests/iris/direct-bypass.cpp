// Standalone: c++ -std=c++20 -I. tests/iris/direct-bypass.cpp $(pkg-config --cflags --libs Qt6Network) -o direct-bypass-test
#include "include/configs/IrisRuDef.h"
#include <cstdio>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "failed: %s (%d)\n", #x, __LINE__); return 1; } } while (0)

int main() {
    using namespace Configs::IrisRuDef;
    Rules defaults;
    CHECK(decode({}, defaults).isEmpty() && defaults.useBundled && defaults.apps.isEmpty());
    CHECK(encode(defaults).isEmpty());
    auto bundled = QStringList{"example.org", "login.example.org"};
    CHECK(compile(defaults, bundled).size() == 1);
    CHECK(compile(defaults, bundled).first().value("domain_suffix").toArray().size() == 2);
    CHECK(ParseDomains("www.example.org\nwww.example.org\n127.0.0.1\nexample.org/path\n").size() == 1);

    QString n;
    CHECK(normalize(Kind::App, " C:/Example/Editor.exe ", n).isEmpty() && n == "C:\\Example\\Editor.exe");
    CHECK(!normalize(Kind::App, "foo/*.exe", n).isEmpty());
    CHECK(normalize(Kind::Domain, "*.ExAmPle.COM.", n).isEmpty() && n == "example.com");
    CHECK(normalize(Kind::Domain, QString::fromUtf8("пример.рф"), n).isEmpty() && n == "xn--e1afmkfd.xn--p1ai");
    for (const auto &s : {"https://example.com", "example.com:443", "192.0.2.1", "*", "com"})
        CHECK(!normalize(Kind::Domain, s, n).isEmpty());
    CHECK(normalize(Kind::Network, "2001:db8::3/64", n).isEmpty() && n == "2001:db8::/64");
    CHECK(normalize(Kind::Network, "192.0.2.13", n).isEmpty() && n == "192.0.2.13/32");
    CHECK(normalize(Kind::Network, "192.0.2.13/24", n).isEmpty() && n == "192.0.2.0/24");
    for (const auto &s : {"0.0.0.0/0", "::/0", "192.0.2.1/33", "2001:db8::1/129", "1", "fe80::1%eth0"})
        CHECK(!normalize(Kind::Network, s, n).isEmpty());

    Rules input;
    input.apps = {"Editor.exe", "C:/Example/Other.exe"};
    input.domains = {"Example.COM", "example.com."};
    input.networks = {"192.0.2.1", "192.0.2.1/32"};
    input.excludedDomains = {"login.example.org"};
    Rules result;
    CHECK(decode(encode(input), result).isEmpty());
    CHECK(result.domains == QStringList{"example.com"});
    CHECK(result.networks == QStringList{"192.0.2.1/32"});
    CHECK(result.excludedDomains == input.excludedDomains);
    const auto rules = compile(result, bundled);
    CHECK(rules.size() == 5);
    for (const auto &r : rules) CHECK(r.value("outbound") == "direct" && r.value("action") == "route");
    CHECK(rules.at(0).contains("process_path"));
    CHECK(rules.at(1).contains("process_name"));
    CHECK(rules.at(2).contains("domain_suffix"));
    CHECK(rules.at(3).contains("ip_cidr"));
    CHECK(rules.last().value("mode") == "and");
    const auto logical = rules.last().value("rules").toArray();
    CHECK(logical.at(0).toObject().value("domain_suffix").toArray().size() == 2);
    CHECK(logical.at(1).toObject().value("invert").toBool());
    CHECK(logical.at(1).toObject().value("domain_suffix").toArray().first() == "login.example.org");

    result.useBundled = false;
    CHECK(compile(result, bundled).size() == 4);
    CHECK(!decode("{", result).isEmpty());
    CHECK(!decode("{}", result).isEmpty());
    CHECK(result.useBundled && result.apps.isEmpty());
    std::puts("Iris direct bypass: PASS");
}
