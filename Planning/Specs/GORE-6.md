## Player experience

A player can come back to the scene of a fight and recognize the aftermath. A fresh spawn restores a complete body while pieces from the previous life remain where they landed. The effect is always on.

## Behavior

Keep the recent piles on each viewing client, including parts cut off before death and pieces from valid Freeze shatters. Leave combat authority, scoring, spawn timing and the new pawn’s collision unchanged. Old parts must never stop movement or take another hit. Stop simulating settled piles and discard the oldest first when the local limit is reached. Use a 30-second lifetime and space for eight deaths plus eight sets of earlier wounds as the initial tuning.

## Acceptance checks

- Verify direct and cumulative cuts, a complete new body, normal damage and repeated eliminations through the same space.
- Verify visible settled pieces, disabled physics, eviction on the ninth pile and timed cleanup without another kill.
- Check normal and instant kills against bots, plus suppression while a player is frozen.
- Review a continuous in-engine clip across two lives. Leave the story open for player feedback on duration and density.
