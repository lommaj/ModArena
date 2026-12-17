## Player experience

Load the base catalog first, then explicitly mount only the selected conversion. Reject duplicate IDs, missing presentation, unsupported behavior and incompatible clients before the match.

## Behavior

- Each entry owns its local identity, localized name, category, inventory slot, approved visual references, gameplay behavior ID, pickup and resource rules, event labels and bot preferences. A mod can replace the whole list. A server advertises its catalog digest and enforces ownership.

## Automated checks

Validate every shipped catalog from a clean install. Attempt duplicate IDs, unavailable modes, wrong hashes and missing assets. Play A to B to base and assert no items or HUD icons from a previous mod survive.
