## Player experience

Before joining a match, a player can choose how their character looks and rotate a full-body preview. A close view shows the face and hair. A team preview shows how the outfit will look to allies and opponents. The choice survives a return to the lobby, rematch and restart. A player who skips customization can start immediately.

## Behavior

- Offer distinct adult appearances with named portraits and a clearly highlighted current choice. Support pointer and keyboard navigation, preview rotation, close inspection, applying a selection, canceling edits and restoring defaults.
- Use a versioned catalog of approved avatar identifiers, mesh and material options. Persist a validated local choice. Ignore retired or malformed identifiers and select a known default. Keep the last confirmed choice when canceling.
- Send the identifier to the host for validation and replicate the accepted appearance to everyone, including late joiners. Reapply it when the player respawns, travels, changes team or returns for another round. Never load an arbitrary path supplied by a player.
- Reserve team color for the host. Preserve the selected face, hair and neutral clothing accents when applying red or blue. Add a distinct symbol to each team's shoulder and back markers for color-independent recognition. Free-for-all uses individual colors.
- Give bots varied appearances. Choices must have identical collision, movement, equipment permissions, hit regions, health, scoring and visibility rules. The host may restrict the catalog to compatible entries.

## Automated checks

1. Exercise selection, rotation, apply, cancel and reset with both keyboard and pointer. Restart and verify only the committed choice returns. Load an invalid saved identifier and verify the default.
2. Connect two clients using different choices, then join a third. Require agreement on approved identifiers and team markers before and after respawn, side swap, level travel and rematch. Verify rejected identifiers cause a logged fallback with no asset path lookup.
3. Compare all accepted variants on the same movement, damage and objective fixtures. Require identical gameplay results, capsule sizes, joint coverage and scoring. Check that dedicated servers keep only the identity data.
4. Capture identical front, side and rear camera views of each appearance in neutral, red and blue kits in daylight and shade. Compare the preview with gameplay and check team symbols in grayscale. Review occlusion, missing materials and contrast at the far end of a bridge.
