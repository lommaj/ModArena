# Arena ambience

Each room has an eight-second stereo loop. The sound stays diffuse so a player can still pick out directional action cues. Slow changes in the air and machinery take the place of isolated sounds that might suggest movement, a pickup or a round event.

| Layout ID | Theme | Design |
| --- | --- | --- |
| PumpHouse | Turbine gallery | A motor at 61.25 Hz, a slightly offset upper partial and hollow air through the pump aisle. |
| Spillway | White water | A broad low rush beneath a wide, slowly shifting spray. |
| Foundry | Furnace draft | A heavy centered draft, low metal resonance and a soft furnace roar. |
| Sunlock | Courtyard breeze | Air moving through an open court with light, hollow reflections. |
| Cableworks | Span in the wind | Wind across the elevated route with a thin, sustained cable resonance. |
| Saltworks | Dry louvers | Dry air through windcatchers, with a brighter fringe over the salt beds. |
| Conduit | Induction vault | A close, steady electrical hum with narrow resonances in the enclosed room. |

## Origin and generation

The original theme parameters and synthesis are in [ArenaAmbience.cpp](../../Source/ModArena/ArenaAmbience.cpp). All sound comes from arithmetic in the project. There are no recordings, sampled instruments, external sound libraries or downloaded inputs. The loops add no Content files to the [package ledger](Inventory.md). Distribution terms for project-created material remain a separate release decision.

Each layout supplies four filtered noise bands. Every band has separate deterministic center and side streams. The low bands favor the center to keep the sound stable on headphones and in mono. The filters run on the last second of the loop before printing the first frame. The modulation and motor tones complete whole cycles, so playback can wrap directly without a fade to silence.

[ArenaAmbience.h](../../Source/ModArena/ArenaAmbience.h) exposes the theme name and generates 192,000 stereo frames at 24 kHz. Each frame contains left then right signed 16-bit samples. Unknown layouts clear the output. The shipping dedicated server omits synthesis.

[ArenaRoomSound.cpp](../../Source/ModArena/ArenaRoomSound.cpp) generates one loop on a worker and queues half-second blocks. The raw target is 500 RMS per channel with a soft peak ceiling of 2,300. At full player volume, the 0.55 playback multiplier puts the bed near −41.5 dBFS RMS, about 17 dB below the nominal local action level before output processing.

## Verification

Run the client automation test `ModArena.Audio.Ambience`. It regenerates every layout twice, checks format and repeatability, compares the seven themes, and measures channel correlation, DC offset, peak, 125 ms windows and sample steps including the wrap. It needs no audio device. The 16 December editor test passed for all seven themes in `Saved/LobbyTest/20261216-184057-45004-Units`.

Use PowerShell 7.4 or later for a second check that exercises the Unreal audio mixer. These runs use the deterministic offline device. The mixer probe checks the output in memory. It does not capture a microphone or change desktop volume.

```powershell
.\Tools\TestLobby.ps1 -Case Units
.\Tools\TestLobby.ps1 -Case RoomMixer
.\Tools\TestLobby.ps1 -Case ActionMixer
```

The 48 kHz stereo output in `20261216-184112-5084-RoomMixer` played across an entire loop with one active environment per world. Each full-level recording covered 431,104 frames. All complete 100 ms windows were audible in the signal. Muting and travel to setup yielded zero peak and no old playing voice survived travel.

| Room | Full RMS | Half RMS | Restored RMS | Lowest full-level 100 ms RMS |
| --- | ---: | ---: | ---: | ---: |
| Pump House | 0.0059175 | 0.0030552 | 0.0059596 | 0.0044258 |
| Spillway | 0.0059171 | 0.0030123 | 0.0059365 | 0.0047349 |

The isolated action-cue regression passed in `20261216-184128-50372-ActionMixer`. These are automated signal checks. Spatial clarity in a busy match still needs a listening review. This change followed the 1.0.1 Roster101 package.
