# Offline content plan review

Use [content_plan.py](../../Tools/ContentPlan/content_plan.py) to examine the exact set of data packages a conversion would require. Python 3.11 or later and the standard library are sufficient. This standalone review tool reads a local catalog and previously supplied objects. It prints JSON and never fetches, installs, mounts, activates or launches anything. The in-game Mods browser and current host receipt checks remain separate.

## Reproduce the example

Run these commands in PowerShell 7 from the project root. Substitute the path to a Python 3.11+ executable for `py -3` if needed.

```powershell
$tool = 'Tools/ContentPlan/content_plan.py'
$sample = 'Tools/ContentPlan/example'
$target = @('--objects', "$sample/objects", '--game', '1.0.7', '--runtime', '5.9.0')
$review = py -3 -I -B $tool review "$sample/catalog.json" @target
if ($LASTEXITCODE) { throw 'Review failed' }
$review
```

[Switchback](../../Tools/ContentPlan/example/catalog.json) declares a CTF preset and two rules packages. Both need Stride. The review shows Stride, Glide, Classic and Switchback in that order. The shared dependency occurs once. Its exact version is 1.0.0. The expected example plan digest is `0895b6bf2d9e5ea315d5cccf60276d556c231938f4663a6cb9378b82bae0a73c`.

Read every package's author, source, rights, requested permission, entry point, dependencies and asset declarations before deciding whether to keep a pin. Declining requires no cleanup. If you decide to retain the review, save a fresh file outside game directories. Record its **plan digest** independently.

```powershell
$lock = Join-Path ([IO.Path]::GetTempPath()) ("Switchback-" + [guid]::NewGuid() + ".json")
$review | Out-File -LiteralPath $lock -Encoding utf8 -NoClobber
$trusted = '0895b6bf2d9e5ea315d5cccf60276d556c231938f4663a6cb9378b82bae0a73c'
py -3 -I -B $tool verify $lock --digest $trusted @target
if ($LASTEXITCODE) { throw 'Pinned set failed verification' }
```

Verification reads only that pin and its referenced objects. Keep those objects even when the catalog changes. Reading a new digest from an untrusted replacement pin would defeat the check. A server announcement cannot grant a permission or approve a replacement.

To review an upstream update, place all versions' objects in the same independent inventory. Run the following against the revised catalog. The command validates the previous pin and prints differences to standard error and the proposed plan to standard output. It leaves the old file intact. Review a changed source or rights declaration even when the version and asset bytes match.

```powershell
py -3 -I -B $tool review .\revised-catalog.json --previous $lock --digest $trusted @target
```

## Plan format 1

The catalog has exactly `format` equal to integer 1, `root` with `id` and an exact `version`, and an unordered `packages` array. The example shows the complete shape. This envelope extends conventions from [the local rules manifest](CreatorGuide.md). It has its own schema and does not belong in the active Mods directory.

Each package declares integer `api` 1, `id`, `kind`, `version`, `entry`, `author`, `rights`, `dependencies`, `source`, `game`, `runtime`, `permissions` and `assets`. No extra fields are accepted in selected records. Package versions and target versions use three unsigned decimal components with at most six digits each and no redundant leading zeros. Both game and runtime must equal the explicit local target. Use `local` or a repository label of the form `https://github.com/owner/repository` for source. This string is review metadata. No network request or authorization follows it.

| Kind | Entry | Sole requested permission | Exact declared assets for package ID Example |
| --- | --- | --- | --- |
| rules | Example.ini | numeric-rules | Example.ini |
| content | Example | cooked-content | Example-LinuxServer.pak and Example-Win64.pak |
| conversion | DM, TDM or CTF | select-playlist | Example.conversion.json |

A conversion may appear only at the root. Each asset lists its logical `path`, individual `rights` and lowercase hexadecimal `sha256`. The permissions array must exactly match the row's single declaration. Native extensions, scripts, executable paths, extra permissions and claims of automatic trust are refused. Author and rights declarations are mandatory printable text. Their truth and sufficiency still require human review.

Supply a trusted local inventory directory. Each nonempty object is named by its 64-character lowercase SHA-256 alone. Display names and origins never select filesystem paths. Each selected object is hashed in full once. Links and junctions in the inventory path are refused. Store objects on a local drive, avoid mapped network locations and prevent concurrent changes. The resolver refuses obvious DOS/Windows executable, ELF and shebang headers. These checks cover metadata and content identity only. They cannot certify a file's format, inspect executable logic inside cooked data, validate numeric gameplay semantics or establish publisher identity. Cooked packages in tests are inert byte fixtures. No resulting plan authorizes a game to use untrusted cooked data or executable code.

## Selection and replay

1. IDs are 1–40 ASCII letters, digits, underscores or hyphens. References compare case-insensitively. Catalog spellings must be consistent across versions. Duplicate ID/version candidates and repeated dependency names are errors.
2. Dependencies use `{"id":"Stride","version":"1.0.0"}` or a bounded expression such as `>=1.0.0 <2.0.0`. The resolver visits declarations in their stated order, trying the highest numeric version first and backtracking when later constraints conflict. It selects one exact release per ID. A digest failure or denied permission stops review without silently selecting an older candidate.
3. Dependencies precede dependants in depth-first order. Asset rows are sorted by logical name. Catalog row order and JSON property order are immaterial. Dependency order remains significant for rules overrides. The pin contains only the selected records, including their original declarations, and exact target versions.
4. The digest is SHA-256 over the pin before adding its `digest` member, encoded with Python's JSON serializer using sorted keys, ASCII escaping and separators `,` and `:` without whitespace. It differs from a file hash of pretty-printed JSON and from the runtime's numeric rules and peer fingerprints. Replay requires that independent digest, the same resolved closure and order, and matching object bytes.
5. Limits are 8 MiB per input document, 256 indexed versions, 64 KiB per canonical selected record, 16 dependencies per record, 16 levels, 64 selected packages and 4,096 candidate attempts. Failures exit nonzero with a reason such as `missing-version`, `version-conflict`, `cycle`, `wrong-runtime`, `unsupported-entry`, `missing-rights`, `executable-denied`, `digest-mismatch` or `pin-mismatch`.

## Automated coverage

```powershell
py -3 -I -B Tools/ContentPlan/test_content_plan.py -v
```

The isolated suite covers the first two [WORKSHOP-4 checks](../../Planning/Specs/WORKSHOP-4.md) at the resolver boundary. It compares independent client and server inventories under all 24 catalog permutations, verifies ordered overrides, exercises overlapping and conflicting version ranges, replays a pin after the upstream catalog disappears, and checks rejection reasons and unchanged bytes. CLI checks run in isolated Python subprocesses. No UE session or Docker daemon is required.

Staging, rollback after interrupted activation, native trust management, package mounting and multiplayer admission remain separate work. The current [community profile flow](CommunityVersions.md) continues to use its existing recipe and receipt formats.
