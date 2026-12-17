## Player experience

Paste a public GitHub repository URL in the mod browser to read `modarena.json` from its default branch, or paste a GitHub blob link to a specific JSON recipe. Review the profile ID, version, author and usage rights. Install only after selecting Install. Once installed, the profile can be rediscovered and loaded without the network. Removing it leaves the bundled profiles intact.

## Behavior

- Construct the raw HTTPS address from validated GitHub path components. Reject credentials, alternate hosts, query strings, path traversal, escapes, executable filenames and unexpected link types. Download a single UTF-8 recipe with a 15-second timeout and a 64 KiB response budget. Reject unsuccessful, redirected, empty and oversized responses.
- Validate the API 1 profile format used by `Mods/Fixtures/Drift.profile.json`. Require a portable ID, exact version, attribution, rights, a dependency array and at least one supported numeric rule. Allow an empty dependency list or one pin to Foundry 1.0.0. Reject duplicate fields, extra directives, out-of-range settings and fractional goals. No executable code, plugin, archive or asset installation is supported.
- Publish only the reviewed recipe under `Saved/CommunityMods/<id>.profile.json`. Protect built-in names and existing files. Resolve it through `Community_<id>` and revalidate its contents on every load. Generate the sorted numeric Arena settings and digest locally. Do not pass untrusted text to the engine INI parser.
- Show the failure reason and clear a stale review on a failed fetch. A browser closed before completion must not install anything.

## Automated checks

Run the following from the project root against the rebuilt editor.

```powershell
& "$HOME\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\ModArena.uproject" -nullrhi -unattended -nop4 -nosound -NoSplash -NoLiveCoding '-ExecCmds=Automation RunTests ModArena.Workshop.CommunityProfiles' '-TestExit=Automation Test Queue Empty' "-AbsLog=$PWD\Saved\CommunityProfiles.log"
```

Require the named test to finish with a success result in the log. Treat missing discovery, failed assertions, termination or timeout as failures. The test uses a unique local automation directory and the Drift fixture. It checks repository and file URL conversion, rejects unsafe URLs and rules, verifies review before writing, installs once, creates a fresh browser and resolves Drift with its pinned settings. It also checks protection against overwrites, a changed local ID and unsafe removal, then removes the fixture and reloads the bundled Foundry profile.

The fixture suite runs offline. Separately verify an actual download from a public test repository, plus a missing file, before marking network integration complete.
