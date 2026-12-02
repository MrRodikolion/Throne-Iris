# Server routes · Desktop

Open **Server routes → Add rule**, enter a name, select the fixed server, and enter one executable, hostname or IP/network per line. The editor shows a searchable list of desktop applications linked to local executables. Check the apps to include; searching does not clear checked entries. Choose an executable manually or use the running and recent apps picker when the app is not listed. A domain includes its subdomains; plain IP addresses are accepted alongside IPv4/IPv6 CIDRs. Select **OK** to save and reconnect an active session.

A match in **any** of the three lists is enough. The first matching Iris rule wins. Throne's existing explicit routing and safety rules (including endpoint gates and a block-all policy) still take precedence; Iris pins beat the optional Direct bypass list. Unmatched connections follow the existing configuration.

Changing the main server does not change a rule's target. Targets use the local database profile ID, not the display name: after a target is deleted, select a replacement in the rule. Until you do, a new connection fails with an explicit error rather than using some other server. Auto-selector targets and extra-core/full-config targets aren't fixed routable outbounds. Opaque full configurations and locked raw routing cannot be combined with these rules.

Rules act on traffic that actually reaches the core, not on all PC traffic automatically. Use TUN for applications that do not respect system proxy settings. Exact executable names/paths depend on what the OS reports; picking a file is preferable. Existing OS-level exclusions still apply. With an empty list the original routing configuration is unchanged.
