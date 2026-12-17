## Problem

Each packaging job starts a project copy. Keeping the compiler cache, shader output and staging tree in every copy can fill the system drive within a few days of iteration. A local review should also be able to keep the encoded movie without accumulating every raw frame.

## Scope

Keep fresh package jobs on the designated build volume. Support a caller-supplied output root for other workstations and keep explicit resume and refresh locations. Only clean confirmed project outputs. Leave the installed engine, shared caches, working checkout, playable builds, saved user data and unrelated directories intact.

## Acceptance checks

- Confirm all three entry points use the build drive without running an engine build. Preserve the opt-in diagnostic launch guard.
- Archive historic project inputs, build receipts, portable packages and logs. Verify matching SHA-256 hashes before releasing original files.
- Confirm all desktop launch targets and previous review movies remain available. Confirm the wound capture validates its movie before removing only its own raw frames.
- Report the measured change in system drive free space.
