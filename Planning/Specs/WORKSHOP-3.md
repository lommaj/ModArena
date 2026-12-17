## Player experience

A player can select an installed community rules profile, see its name and effective changes, play with those rules and find the same profile after a relaunch. Removing the profile restores a playable built-in choice. The base game and unrelated installations remain intact.

## Behavior

- List validated user installations separately from built-in profiles. Show the selected identifier, author, version and effective settings. Keep installation, activation and removal as distinct actions. A highlighted profile takes effect only when chosen.
- Resolve the selected version and its data dependencies through the same validation path on launch and relaunch. Apply declared movement, scoring and switches where allowed by the playlist. Explain fixed overrides and show the effective values. Never run downloaded code as part of profile activation.
- Persist an unambiguous local selection. A fresh process must resolve it again before play. If it is missing, modified, incompatible or corrupt, show the reason, recover to a known built-in profile and clear stale options.
- Keep an active match on the server's resolved rules for its lifetime. Compare profile identity and digest on join. A mismatch must provide actionable guidance before the guest can play.
- Remove only the selected local installation after explicit user action. Warn about dependent profiles and active use. Clear affected selections and cached rules, refresh the list and restore a valid built-in choice. Never change bundled files or other profiles.

## Automated checks

1. Install a deterministic data-only fixture in an isolated user directory. Select it in setup, launch a compatible match and compare measured movement, scoring target and switch behavior with the profile and with the built-in baseline.
2. Close the game and launch a new process against the same directory. Verify the retained selection, version, digest and effective rules. Test a compatible guest and a guest with mismatched content.
3. Delete, alter or invalidate the fixture between launches. Verify a clear failure reason and safe fallback without a crash or mixed profile state. Check a failed removal leaves the installation usable.
4. Remove the selected profile through the UI and relaunch. Verify the installation and preference are gone, a built-in match works and checksums of built-in content and unrelated user profiles are unchanged.
