# Hosting a reviewed community profile

The private Docker launcher supports API 1 numeric profiles, [API 2 equipment selections](CatalogRecipe.md) and [API 3 artwork](GlyphDuel.md) in **Deathmatch**, **Team Deathmatch** and **Capture the Flag**. It needs a paired Windows Shipping release and matching server image carrying the `receipts-v1` capability. API 2 needs the additional `io.modarena.catalog=arena@1` image label and a matching catalog in the Windows game. API 3 also needs `io.modarena.art=glyphs-v1` on the image and a client with bitmap support. The launcher shows the new display names, colors and bitmaps before approval. A Roster101 host can still run CrestDuel but cannot run GlyphDuel. Older releases keep their previous profile choices.

1. On each PC, [install the exact community versions through Mods](CommunityVersions.md), starting with the oldest ancestor. The permitted chain contains one to four community profiles and may start with bundled Foundry 1.0.0. The host needs a managed installation of every community profile. Copying a JSON file alone does not provide the review receipts.
2. Open **ModArena Server** or `HostParty.cmd`. Press Enter for local play, or use the existing private LAN invitation option. Choose DM, TDM or CTF and an arena. Leave the score limit blank to use the recipe goal.
3. Answer **Y** to **Customize rules, clock or movement?** Enter **Community**, then the installed leaf profile ID, such as `LongDrift`. Use the ID from Mods without a prefix, URL or filename.
4. Check the load order, versions, source, author, rights, numeric overrides, selected equipment and fingerprints. Later profiles override earlier ones. Type **YES** to approve that plan. Any other response cancels before Docker starts. Set the clock and movement switches as usual.
5. Both players select the leaf under **Mods** using **Use selected mod** before joining the server. If a version differs, check the dependency identified by the join screen, install or roll back the relevant recipes and try again. The server sends no automatic installs. To change the hosted profile, end the server with Ctrl+C and run the launcher again.

## Files and verification

The Windows desktop launcher reads the Shipping game's local application data folder `%LOCALAPPDATA%\ModArena\Saved\CommunityMods`. It reads the original recipe, original receipt and the active upgrade if any. The inactive upgrade, unrelated profiles and other user files stay out of the staged folder. The launcher rechecks the approved byte hashes immediately before staging. If installation changed, start the review again.

Docker mounts the temporary staging folder read-only at `/opt/shipping/ModArena/Saved/CommunityMods`. Each room has its own copy. The host's later changes cannot update it during play or a rematch. Normal shutdown removes the copy. If the launcher process is forcibly terminated, a temporary folder may remain under `%TEMP%\ModArenaHost-<guid>`.

The launcher passes the chosen profile in the normal game URL and the ordered lowercase receipt hashes in a separate server argument. It never passes a GitHub URL, executable extension or arbitrary game options. Unreal validates the receipts against the recipes and effective rules before accepting the room. The Windows bridge waits for confirmation of the correct package count. Receipt digests pin the operator's local sources. Players compare the game's source-independent network fingerprints. Neither mechanism authenticates the author.

## Dedicated server verification

The isolated run in `Saved/ReviewedRoom/20261216-161559-47624` exported a four-profile chain from the installer, including a parent upgrade. The launcher staged nine reviewed files. The server resolved the same chain from Foundry through ProofBase, ProofWing, ProofLink and ProofTail, then opened Pump House with a goal of 21. It refused a stale host pin, a missing parent, an unmanaged parent and modified content. Windows UnrealEditor-Cmd returned status zero after each graceful shutdown despite logging a status-3 exit request. The check requires the refusal, explicit exit request, termination and no active room. The launcher independently requires the server approval marker before offering a connection.

`Tools/TestCommunityAdmission.ps1` and its `-Inherited` variant verified eight direct login cases with separate processes on loopback. The server named Drift 1.0.0 for missing or changed rules and Glide 1.0.0 when a parent was absent or its author had changed. Matching guests joined after the refusals. A host missing its required plan refused play. A Foundry host accepted a guest with a different local selection. Reports under `Saved/CommunityAdmission` are `20261216-161227-3032` and `20261216-161255-33284`.

## Two Windows installs on Docker

The Reviewed server ran as user 19001. Offline checks mounted nine verified files read-only and compared their contents, then checked launch parameters for DM, TDM and CTF. The full network exercise used **DM on Foundry**. Each separate Windows install selected ProofTail in Mods and joined via the local Docker option. The operator chose a one-point limit, overriding the recipe goal of 21. The four packages set speed to 985.

Both seats voted for each match. A different player won the rematch. The server validated the four packages in all three lobbies. All six logins carried the same final fingerprint and three ordered parent fingerprints. After leaving, one player reactivated Foundry and started a solo Pump House game. The original community files remained intact. See `Saved/ShippingRoom/20261216-162727-35704` and [packaged results](../ShippingMatrix.md#reviewed). These are isolated installer fixtures. Successful live GitHub installation of a public recipe remains open.

## Offline checks

* `powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Tools\TestCommunityHost.ps1` exercises the menu, cancellation, load order, upgrades, rollback, stale reviews and isolated staging using synthetic receipt fields.
* `powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Tools\TestHostOptions.ps1` checks the built-in launcher choices.
* In Git Bash, `bash Tools/TestCommunityEntry.sh` checks the final argument lists and rejection cases without running Docker.
* `Tools/TestReviewedRoom.ps1` is the separate UE integration check. It uses the actual installer, export and loopback game processes to verify accepted and refused plans.
