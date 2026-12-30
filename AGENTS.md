# ModArena reviews

## Visual direction

Use `modarena-3d-studio` for all ModArena 3D work, including resumptions and repairs. Follow its checks from reference-led concepts and independent review through editable Blender source, PBR baking, animation, export, Unreal integration and local play. Use the approved rotary Vortex PT92 as the quality benchmark for material separation, functional detail, wear and motion. Keep each asset's own identity and handling. Record approval separately for each revision.

For new or visually redesigned assets, follow [ModArena visual direction](Docs/VisualDirection.md) and use the shared `game-art-direction` skill when available. Generate the design from actual references before modeling. Use Codex image generation or Nano Banana 3 in the Antigravity console when available. Review the chosen matched views independently before construction. Reserve the integrated forearm mount for Instagib Lance. Preserve the approved space backgrounds. Keep reference images and review media outside Git.

For each new design, [check the family references](Docs/VisualDirection.md#keep-related-assets-consistent) before generating the first player view. Give every contributor the same source and exact reference revision from the private art library. Keep candidates distinct from user selections. Preserve any narrower approval, such as a materials-only study.

## Gameplay previews

For substantial visual milestones, use `$modarena-preview` and link one local MP4. For the lab, run `.\Tools\PreviewLab.ps1` on the tested build. Show the changed behavior. Skip GIFs, uploads and frame-by-frame inspection. For nonvisual changes report the relevant test result.

For phone playback, share the compact MP4 by default. Run `./Tools/ExportPhonePreview.ps1 -Source <finished.mp4>` with PowerShell 7.4 or later. It writes a verified copy under `Phone` next to the original, targeting under 3 MB per clip.

Do development and bulky temporary work in `C:\MA-Work\<task>`. D: is a hard disk and is for archives only, so do not build, render or stage there. Docker is the exception: `D:\WSL`, `D:\MA\Linux59` and the scripts that serve them stay on D: for now. Pass `-Job C:\MA-Work\Linux59` to `Tools\DockerArena.ps1` for a Linux server built after December 28, 2026. After verifying the phone copy, remove the full-size preview, duplicate encodes, numbered frames and temporary audio generated for that take. Expire shared preview copies after 24 hours. When available, run `work/Expire-ModArenaPreviews.ps1 -Schedule` from the chat workspace for files in `outputs/Phone`. Limit cleanup to generated ModArena previews. Preserve builds, test evidence, source assets, user files and any files still needed for a retry.

## Temporary 3D approval assets & release highlights

Whenever creating or substantially revising 3D assets (weapons, characters, props, or map geometry), produce a temporary approval pack outside Git at `C:\MA-Work\Approval\<version>\`:

- `highlights\` — curated showcase sheets/composites plus one compact `<3 MB` H.264 `+faststart` MP4 reel intended for the GitHub Release page once approved and shipped.
- `review\` — per-asset verification renders (`Armory\`, `Crew\`, `Workshop\`, `Maps\`, etc.) for adversarial QA and John's sign-off.
- `APPROVAL.md` and `manifest.json` — version/commit/playtest header, honest milestone status (`implemented`, `automatically tested`, `visually reviewed`, `player-approved`), known medium/cosmetic notes, and exact post-ship cleanup commands.

Never commit `C:\MA-Work\Approval\` to Git, keep local media out of issues, and never upload approval media or create a GitHub Release before John explicitly approves shipping that version. Once a version ships, upload only `highlights\` to its GitHub Release page, then remove the temporary approval assets locally using `pwsh -NoProfile -ExecutionPolicy Bypass -File .\Tools\Clean-ApprovalAssets.ps1 -Version <version> -PurgeAll -Execute` (omit `-Execute` first for a dry-run preview; use `-KeepHighlights` if keeping `highlights\` locally).

## Playable link to the latest

Every milestone report must include:

1. A verified `%USERPROFILE%\Desktop\ModArena Latest.lnk` shortcut pointing to the current compiled `ModArena.uproject` / `UnrealEditor.exe -game` Lobby build (`?Front=Setup`). Create or refresh it if missing or stale without overwriting pinned shipping shortcuts (`ModArena.lnk`, `ModArena Demo.lnk`, `ModArena Server.lnk`).
2. Clickable `file:///` links to both the playable launcher (`%USERPROFILE%\Desktop\ModArena Latest.lnk`) and the latest `<3 MB` MP4 highlight/preview reel.

## Independent review

For every new or revised deliverable in this project, ask a separate adversarial subagent to review the actual result before presenting it. Give the reviewer the user's requirements, relevant references and test evidence. For art, include matched close and gameplay-distance views. For code, include changes and test results. Request specific defects, likely causes and a way to verify each fix. Fix confirmed issues and have the reviewer check the revision. Report unresolved gaps. Use Blender studies and automated measurements for inspection and follow the MP4 rules above for game captures.

## Issue tracking

Use [Planning/ISSUES.md](Planning/ISSUES.md) to keep the private lommaj/ModArena tracker current. Add substantial unrelated discoveries as new epics and stories. Record test evidence before closing each completed story, then check the parent. Leave pending player approvals open. Keep local media out of issues.
