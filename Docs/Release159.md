# ModArena 1.5.9: Maps

## Maps
- **2Fort** is a rainy neon city with a new look inside and out, and red and blue flags you can tell apart.
- **Dust II**, **Inferno** and **Nuke** have new layouts and full new desert art.
- **Office**, **Badlands**, **Dustbowl** and **Morpheus** have new layouts in a plain block look. They are playable now; their art follows in later updates.
- Sunlock and Cableworks are retired. Old links and server settings that name them open 2Fort.

## Weapons: still in progress
- Most weapons have new models, hands and reload movements.
- 15 weapons and items still use their older models, and the set has not had its final review. Expect changes in later updates.

## Good to know
- Game and server must both be 1.5.9. Version 1.5.7 cannot join a 1.5.9 server, and the other way round.
- Online bots play in Deathmatch, Team Deathmatch, Capture the Flag, Clan Arena, Domination and Duel. Modern Strike and Squad Fortress class matches need at least two people.
- On Orbital, bots often jump off the edge. This was already so in 1.5.7.

## Downloads
- **Windows game, three files, 5.5 GB together:** `ModArena-Windows.zip`, `ModArena-Windows-part2.zip` and `ModArena-Windows-part3.zip`. Unpack all three into the same folder, then open `Windows` and start `Play ModArena.cmd`. All three are needed.
- `modarena-server-linux-amd64.tar.gz`: the server for Docker or Unraid, with its checksum and a steps page.

- **Only for building from source:** `SM_SC_DesertWestR2.uasset` and `SM_SC_DesertEastR2.uasset` are too large for Git. Run `.\Tools\LargeArt.ps1 -Fetch` in the project folder to download and check them. Players do not need them; the game already contains them.

## Credits
- Many weapons, characters, pickups (including both flags), projectiles and gore pieces were made with [Meshy](https://www.meshy.ai) and changed by ModArena, for example recoloured. [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
- Ground, wall and street textures: [Poly Haven](https://polyhaven.com), CC0.
- Parts of the Rook character: [MakeHuman](https://static.makehumancommunity.org), CC0.
- Some surface pictures on the new weapons and gloves were made with an OpenAI image generator.
