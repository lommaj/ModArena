# Compare local client and host content plans

Use [compare_plans.py](../../Tools/ContentPlan/compare_plans.py) before selecting a content set. The tool answers one question. Do the two reviewed plans for this game and engine version name the same packages, declarations, load order and verified file contents?

This is an offline check. It reads two local snapshots. It cannot authenticate a live host, establish publisher identity, grant permissions, connect to a match, download missing objects or activate a mod. An advertised host digest alone is never approval to trust or install content.

## Compare

Use Python 3.11 or later. The following PowerShell example uses the Python executable bundled with the development editor. Substitute another interpreter if needed. Save or stage both [reviewed plans and their objects](ContentPlan.md) in separate local folders and keep the two approved digests separately. Use a stable snapshot throughout the check.

~~~powershell
$python = "$HOME\Epic Games\UE_5.9\Engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe"
$client = 'D:\Reviewed\Client'
$hostCopy = 'D:\Reviewed\Host'
$clientDigest = Read-Host 'Independently reviewed client plan SHA-256'
$hostDigest = Read-Host 'Independently reviewed host plan SHA-256'
$argsForComparison = @(
    '--game', '1.0.7', '--runtime', '5.9.0',
    '--client', "$client\plans\$clientDigest.json", '--client-objects', "$client\objects",
    '--client-digest', $clientDigest,
    '--host', "$hostCopy\plans\$hostDigest.json", '--host-objects', "$hostCopy\objects",
    '--host-digest', $hostDigest
)
& $python -I -B Tools/ContentPlan/compare_plans.py @argsForComparison
$decision = $LASTEXITCODE
~~~

The example uses the [offline store](../../Tools/ContentPlan/plan_store.py) folder layout. For review files outside a store, substitute the paths to the exact client and host pin files. The tool never reads or writes the store's selection. Supply the game and runtime versions you intend to use. Neither the local object directory nor a digest embedded in a received pin can stand in for a separately recorded approval.

## Read the decision

| Exit | JSON status | Next step |
| --- | --- | --- |
| 0 | `match` | Both pins and their selected bytes passed independent validation and agree exactly. The result describes only these two snapshots. |
| 1 | `mismatch` | Read the ordered `differences` and the retry guidance. Keep the working installation while reviewing a correction. |
| 2 | `unverified` | Stop. Inspect `failures` by side. Restore the trusted documents or matching bytes and check the target versions. Invalid command-line options also exit 2 and print usage. |

A missing package is required by the host and absent from the client's selected plan. An extra package belongs only to the client plan. Unselected files in either object inventory do not count. A changed package reports the client version, host version, field and both declarations. For example, `assets[Glide.ini].sha256` means the two verified plans reference different bytes for the same logical asset. A damaged or absent file needed by an existing pin instead fails verification.

IDs pair case-insensitively. A spelling change still changes the reviewed plan. A dependency reordering can change rule precedence, so the report compares declarations and the relative load order of shared IDs. Changing a package's kind can change its valid permission. An unsupported permission or executable request fails verification before comparison.

## Correct and retry

1. Check the required root, versions and dependencies against an independent trusted source. If a source, author, permission, rights declaration or payload has changed, decide whether to accept it locally. Declining leaves the working set intact.
2. Prepare a separate corrected client plan and object directory. Resolve and verify that exact set, then record the newly approved digest independently. Leave unrelated packages and previous selections in place.
3. Rebuild the arguments above with the corrected client's path and digest and retry against the same approved host snapshot. A subsequent host change requires its own review. Failed checks never authorize a fallback to an earlier package or grant new trust.

## Regression tests

~~~powershell
& $python -I -B Tools/ContentPlan/test_compare_plans.py -v
~~~

The suite isolates client and host inventories in temporary directories and checks file names and hashes before and after each decision. It covers independent digests, missing and extra packages, exact versions, changed source and rights, changed object contents, mixed-case IDs, load order, permissions, refused executable declarations, invalid targets and an explicitly corrected retry. It also checks the three command-line decisions. The byte fixtures need no engine, network service or mounted content. A future multiplayer admission test must separately establish that only matching clients enter play.
