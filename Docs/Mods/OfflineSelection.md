# Stage a reviewed plan outside the game

Use this workflow for local creator testing. Start with [a reviewed package plan](ContentPlan.md) and [compare client and host inventories](PlanComparison.md) where useful. Keep the reviewed digest on a trusted record. A digest downloaded next to someone else's plan does not establish its origin.

## Stage, select and recover

Run in PowerShell 7 from the project root. Set `$lock`, `$trusted`, `$target` and `$sample` as in the Switchback [review example](ContentPlan.md#reproduce-the-example). The commands need Python 3.11 or later. Choose a fresh private directory in a trusted local location. Do not reuse a game installation, the active profile folder or a shared drive.

```powershell
$store = Join-Path $env:LOCALAPPDATA ("ModArenaSelection-" + [guid]::NewGuid())
$tool = 'Tools/ContentPlan/plan_store.py'
$versions = @('--game', '1.0.7', '--runtime', '5.9.0')
py -3 -I -B $tool $store init
py -3 -I -B $tool $store stage $lock --digest $trusted @target
py -3 -I -B $tool $store select --digest $trusted --expect none @versions
py -3 -I -B $tool $store status @versions
```

Stop on any error. Staging copies the exact reviewed bytes under their hashes and verifies them again. It leaves the previous selection intact. To decline, stop before selecting. Approval of a changed source, author, permission, dependency or payload requires a newly reviewed pin.

A later selection requires the expected current digest. This guards against stale choices. Each change replaces a single file holding the current and previous plan IDs after all target checks pass. Another process can continue to use its old pin and objects. To restore the prior choice, substitute the two independently trusted hashes in the following command.

```powershell
py -3 -I -B $tool $store rollback --digest $previous --expect $current @versions
```

The OS releases the writer lock after interruption. A partial temporary file or an unreferenced object may remain and cannot become the selected plan. This tool intentionally retains older objects. Restrict the local store to its owner. A process with permission to rewrite the whole directory can also replace local receipts. No cleanup, game activation, archive mounting, network access or trust transfer runs automatically.

## Try an approved numeric preset

The optional exporter accepts local packages from a single author, numeric `[Arena]` settings and an optional base DM, TDM or CTF recommendation. It resolves the settings in the reviewed dependency order. It preserves the author, notices and plan hash in a new API 1 recipe. It refuses unsupported content, unknown settings, excessive notices, mixed authors and existing output names. Select the recommended mode separately in match setup.

```powershell
$inbox = Join-Path $PWD 'Saved/ModInbox'
New-Item -ItemType Directory -Path $inbox -Force | Out-Null
py -3 -I -B Tools/ContentPlan/export_recipe.py $store --digest $trusted @versions --inbox $inbox
```

This example uses the editor's inbox. For a packaged player, choose that user's ModInbox. Open **Mods → Examples and local files**, rescan and review the recipe before deciding whether to install it. [Local file instructions](LocalFiles.md) cover selection, upgrade and removal. Changing the offline selection never alters an installed game profile. Multiple source packages become one numeric snapshot, so changing an input requires a new review and a new recipe version. Actual cooked assets and complete conversions cannot be loaded through this exporter.

## Recovery checks

December 17 tests used private temporary installations.

- Six store tests included forced process exits immediately before the object and selection file replacements. A fresh process loaded the prior choice both times. The upgrade and rollback path worked with the original source folder disconnected. Two four-object plans retained five distinct files. Changed origin or source bytes, invalid rollback, concurrent writing and stale selection attempts left the previous choice intact.
- Five export tests covered the Switchback example, an incorrect pin, different authors, unsupported conversion fields, existing output and invalid settings. The project recipe validator accepted the generated file with target 5, gravity 1.3 and speed 930.

Run `test_plan_store.py` and `test_export_recipe.py` under `Tools/ContentPlan` with Python's `-I -B` options.
