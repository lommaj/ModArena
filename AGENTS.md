# ModArena reviews

For substantial visual milestones, use `$modarena-preview` and link one local MP4. For the lab, run `.\Tools\PreviewLab.ps1` on the tested build. Show the changed behavior. Skip GIFs, uploads and frame-by-frame inspection. For nonvisual changes report the relevant test result.

For phone playback, share the compact MP4 by default. Run `./Tools/ExportPhonePreview.ps1 -Source <finished.mp4>` with PowerShell 7.4 or later. It writes a verified copy under `Phone` next to the original, targeting under 3 MB per clip.

Keep bulky temporary work on D:\MA when available. After verifying the phone copy, remove the full-size preview, duplicate encodes, numbered frames and temporary audio generated for that take. Expire shared preview copies after 24 hours. When available, run `work/Expire-ModArenaPreviews.ps1 -Schedule` from the chat workspace for files in `outputs/Phone`. Limit cleanup to generated ModArena previews. Preserve builds, test evidence, source assets, user files and any files still needed for a retry.

## Issue tracking

Use [Planning/ISSUES.md](Planning/ISSUES.md) to keep the private lommaj/ModArena tracker current. Add substantial unrelated discoveries as new epics and stories. Record test evidence before closing each completed story, then check the parent. Leave pending player approvals open. Keep local media out of issues.
