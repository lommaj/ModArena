## Scope

Network presentation · ArenaFall.cpp, ArenaRemains.cpp and client start/release timing. Use the counters from #356. Share test setup with #308. Skip historical falls outside the existing replay window.

**Requires** #353, #354, #356.

## Verification

- [ ] Run listen and dedicated roles with a bot, owner, opponent and spectator. Test clean connections plus 60 ms lag, 15 ms variation and 2% loss. Log death timestamp, arrival, first displayed pose, active ticks, release reason, expiry and scoring by life.
- [ ] For an ordinary standing shot with at least 500 ms solo support, inject 0, 100 and 200 ms presentation delay. Require one start and at least 200 ms of visible controlled response per eligible fresh viewer without a new strike. Test the 100 ms follow-up separately. No replay of a stale death, duplicate start, stale hit on a new life or extended contact window.
- [ ] Exactly one frag and death, no corpse blocking authoritative shots, no respawn damage, no gameplay dependence on local final pose and no continuous bone stream. Report the worst observed visible duration for every role. Keep late-join and Freeze regressions passing.

Record the build, test conditions and measured results before closure. Keep clips and raw captures local.
