# ModArena 1.5.3

Draft release notes · [Milestone](https://github.com/lommaj/ModArena/milestone/4)

## Finishing hits

The final hit now determines how a character falls and which part takes the force. The change applies across game modes. Weapon damage, living knockback and scoring stay the same.

- **Limb hits.** With full gore enabled, a lethal hit to an attached hand or foot detaches it. Forearms and calves are more likely to detach than upper arms and thighs. The detached piece takes the hit. For equal impacts, a lighter piece launches faster.
- **Chest hits.** A pistol hit leaves the body intact. A lethal chest hit from a close spread, including the shotgun and primary Flak, separates the shoulders and hips. The torso takes the strongest push along the shot direction. The arms and legs land closer to the point of impact.
- **Movement.** A runner carries their existing momentum into the fall. Pellets landing in the same movement step no longer add an extra shove to the whole body. Later hits can still move the remains.

The new close-spread rule applies within 3 metres to patterns with at least four projectiles. Existing explosive, precision and freeze effects retain their own rules. Local gore settings still control what each player sees.

## Verification for [REACT-19](https://github.com/lommaj/ModArena/issues/360)

The player approved the Foundry comparison. Each trial used an 8 HP target and a lethal 16-damage contact at 2 metres. The table shows horizontal displacement two seconds after impact. Pose and collisions affect the exact distances.

| Hit | Body or torso | Detached pieces |
| --- | ---: | --- |
| Single round to chest | 0.6 m | None |
| Hand | 1.2 m | Hand 8.5 m |
| Forearm | 1.1 m | Forearm 4.1 m |
| Calf | 0.5 m | Calf 3.0 m |
| Close chest spread | 6.4 m | Arms 1.1–2.4 m, legs about 0.5 m |

The editor build passed 19 automation tests, including `ModArena.Reaction.Finisher` and `ModArena.Reaction.FinishingShot`. A four-pellet kill preserved 0 cm/s at rest and 225 cm/s while strafing.

- `TestFirefight.ps1` passed all five fall scenarios and the follow-up sequence with 14 contacts, one frag and a 100 HP respawn.
- `TestWounds.ps1` passed 30 CTF and five Freeze checks.
- `TestReactionNet.ps1` verified 24 reaction events per role on listen and dedicated hosts with simulated lag and packet loss.

Packaged client and server verification is pending.
