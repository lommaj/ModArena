## Player experience

Before adding a conversion or content pack, the player sees exactly which versions, dependencies and assets it needs, who supplied them and what trust is required. The player can cancel or recover the previous working set if installation fails. When a server requires another version, the join screen identifies the differences and explains the next step.

## Behavior

- Read versioned manifests describing package identity, author, compatible runtime and game versions, dependencies, entry points, content digests and asset rights. Distinguish numeric profiles, cooked content and explicitly trusted executable extensions. Keep untrusted executable content out of automatic downloads and activation.
- Resolve a deterministic, dependency-ordered plan with exact versions and verified digests. Show source, changes, conflicts, required permissions and rights information before consent. Reject missing or conflicting dependencies, cycles, unsupported formats, incompatible targets, absent rights declarations and ambiguous identities.
- Pin the approved plan independently of later upstream changes. Any change to a package, origin, version, digest or required trust requires fresh review. A server advertisement cannot grant local trust or authorize installing executable content.
- Stage packages in an isolated user area. Validate the full set before activation, keep built-in assets and unrelated installations intact and preserve the previous working plan. On cancellation, invalid data, interruption or failed activation, restore a coherent previous state. Keep in-use packages pinned until a safe transition.
- Compare the authoritative package plan before joining a hosted match. Identify missing, extra incompatible or mismatched items by identifier and expected version. Permit a retry after explicit local correction. Do not enter play with incompatible content or silently modify the player's installation.

## Automated checks

1. Resolve a versioned conversion and shared dependency from differently ordered manifests on clean client and server installs. Require identical pinned plans and digests. Repeat with an upstream update and verify the existing pin remains stable.
2. Cover a missing version, cycle, conflicting range, wrong runtime, unsupported entry point, incomplete rights metadata, changed digest and an untrusted executable. Require a specific failure and no active-content changes.
3. Interrupt staging and activation independently, decline a trust change and simulate a failed upgrade. Restart and verify the prior plan is playable. Confirm rollback restores prior versions without removing shared dependencies.
4. Join with matching, missing and mismatched plans. Verify only the compatible plan enters play, the other clients see precise remediation and a corrected client can retry. Compare built-in and unrelated package checksums before and after each case.
