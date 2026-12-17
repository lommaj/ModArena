## Player experience

A local launch or unattended package check should run without asking the player to approve inbound connections. The private server remains an explicit choice. Local review and bot play should work while the owner is away from the machine.

## Behavior

- Keep profiling listeners out of ordinary player builds. Use a local default launch that cannot accidentally start hosting. Preserve a separate private-network join option and the earlier working release for rollback.
- Keep firewall notifications and all existing user rules intact. No firewall exceptions, elevated runs, automatic approval or reuse of an older executable's identity to gain access.
- Use the editor for iterative automation. Keep packages with development diagnostics distinct and clearly identified. Make the player package usable without diagnostic flags, an editor or the development checkout.

## Automated checks

Verify the installed game binary and effective launch options. Start a fresh isolated local copy and sample its TCP listeners and UDP bindings. Check the Windows firewall event log for that executable. Repeat with another fresh installation and a rendered launch, open a solo bot match and return to the front end. Check private multiplayer with the matching Docker build separately before switching the main launcher. Record the sampling window and any events or limitations. Do not claim to have tested every firewall configuration.
