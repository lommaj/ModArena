## Player experience

Install a focused equipment pack through Mods using the same single GitHub recipe as other community profiles. Review the author, rights, version, inherited rules and permitted items before applying. Enter Deathmatch, Team Deathmatch or Capture the Flag with a smaller set of familiar equipment. Preserve the player's slot keys and keep armor on the map.

## Behavior

- Support an API 2 leaf pointing to the built-in arena catalog. Require a known catalog revision, the starter and a strictly ordered subset of supported action IDs. Reject incompatible or duplicated actions and third-party executable or asset references.
- Keep API 1 installs and review receipts working. Include the effective catalog and peer digest in the installed plan. A host must review the active set before starting Docker. The server requires a matching client plan before admission.
- Only show the selected slots on the HUD. Preserve existing slot indices, charge limits and armor. Enforce the same set for player grants, server selection, bots, pickups, refill, death and rematch.
- Restore all nine slots after switching back to ordinary rules. Keep other modes independent of this pack. Retain separate tracking for external content packages and new behavior definitions.

## Automated checks

1. Exercise good and invalid recipes, compatibility, authentication of local review records, rollback, missing dependencies, active version and mismatched selection.
2. Use the real lobby to install and select a pack in an isolated test. Check the live pool, player and bot access, armor and visibility past the longest refill time and on rematch. Return to the base catalog in the same process.
3. Check Docker capability gating and a matching installed pair, including refusal with an incompatible client. Keep a live public GitHub download under WORKSHOP-2.
