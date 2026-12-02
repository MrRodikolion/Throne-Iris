# Direct bypass on desktop

**Direct bypass** (formerly **rudef**) sends traffic matching its list directly rather than through the VPN. It is off on fresh installs. Updating preserves your existing switch state and bundled domains.

Open **Iris → Direct bypass → Edit bypass rules** to add applications, domains or IP addresses. A domain entry includes its subdomains. Application matching depends on whether the core can identify the process. You can turn off the bundled domain list or exclude individual bundled entries; exclusions do not cancel your custom rules.

In **Connections**, right-click an application or a connection and use **Add to Direct bypass**. Only fields known for the selected connection are offered. Adding an entry never turns the feature on. If enabled, an active session may reconnect to apply changes.

Direct bypass does not change DNS or the default route. Existing explicit rules, safety restrictions and **Server routes** take priority. Full custom and strict tunnel configurations can prevent it from applying.
