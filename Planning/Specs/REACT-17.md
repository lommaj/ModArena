## Scope

Instrumentation · extend ArenaMotionLog.cpp and the wound test fixtures. Keep counters development-only. Coordinate small hooks in PresentFall, UpdateFall and PresentGuide with the owners of living contact and network replay. Preserve current mode rules.

## Verification

- [ ] Use a life and death event key. Log mode, source, actor type, viewer, ordinary versus special decision, start delay, control lifetime, release reason and any missing-rig or relevance skip. Count an ordinary start and its later interruption separately from route totals.
- [ ] Exercise player and bot ordinary kills in DM, TDM, CTF, Modern Strike and Circuit. Include rail, precision, designated explosion, Freeze, InstaFreeze, lobby/reset and late join. Cover a normal actor and a snapshot target where supported. Run Tools/TestWounds.ps1 plus the added route cases.
- [ ] For freshly observed eligible ordinary deaths require one controlled start per viewer and zero silent skips. Require zero ordinary starts for deliberate shatters and frozen transitions. Reconcile all observed deaths with mutually exclusive outcomes and report counts by mode. Additional sever events cannot increase deaths. No debug traffic or extra scoring in shipping.

Record the build, test conditions and measured results before closure. Keep clips and raw captures local.
