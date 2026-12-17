"""Resolve or verify a local, data-only ModArena content plan. Never activates files."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import stat
import sys

VERSION = r"(?:0|[1-9][0-9]{0,5})(?:\.(?:0|[1-9][0-9]{0,5})){2}"
HEX = r"[a-f0-9]{64}"
PERMISSIONS = {"rules": "numeric-rules", "content": "cooked-content", "conversion": "select-playlist"}
MAX_DOC = 8 * 1024 * 1024
MAX_RECORDS = 256
MAX_PACKAGES = 64
MAX_DEPTH = 16
MAX_SEARCH = 4096


class PlanError(ValueError):
    def __init__(self, code, message):
        self.code = code
        super().__init__(f"{code}: {message}")


def check(valid, code, message):
    if not valid:
        raise PlanError(code, message)


def canonical(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True,
                      allow_nan=False).encode("ascii")


def unique(pairs):
    result = {}
    for key, value in pairs:
        check(key not in result, "duplicate-field", repr(key))
        result[key] = value
    return result


def invalid_constant(value):
    raise PlanError("invalid-json", value)


def local(path, directory=False):
    # All command-line roots must be local. Inspect ancestors too, including
    # Windows junctions. No manifest can supply a path or a URL to this reader.
    p = path.absolute()
    check(not p.drive.startswith("\\\\") and ".." not in p.parts, "unsafe-path", str(path))
    for part in (*reversed(p.parents), p):
        info = part.lstat()
        check(not stat.S_ISLNK(info.st_mode) and not (getattr(info, "st_file_attributes", 0) & 0x400),
              "unsafe-path", str(part))
    check((stat.S_ISDIR if directory else stat.S_ISREG)(info.st_mode), "unsafe-path", str(p))
    return p


def read_document(path):
    with local(path).open("rb") as f:
        raw = f.read(MAX_DOC + 1)
    check(len(raw) <= MAX_DOC, "budget", "Document exceeds 8 MiB")
    try:
        return json.loads(raw.decode("utf-8-sig"), object_pairs_hook=unique,
                          parse_constant=invalid_constant)
    except PlanError:
        raise
    except (ValueError, RecursionError) as exc:
        raise PlanError("invalid-json", str(path)) from exc


def fields(row, names, where):
    check(type(row) is dict and set(row) == set(names.split()), "fields", where)


def matches(value, pattern):
    return isinstance(value, str) and re.fullmatch(pattern, value) is not None


def identity(name):
    check(matches(name, r"[A-Za-z0-9_-]{1,40}"), "invalid-id", repr(name))
    return name.lower()


def version(text):
    check(matches(text, VERSION), "invalid-version", repr(text))
    return tuple(map(int, text.split(".")))


def requirement(ref, exact=False):
    fields(ref, "id version", "dependency")
    name = identity(ref["id"])
    expr = ref["version"]
    if exact or matches(expr, VERSION):
        number = version(expr)
        return name, number, number
    bounded = re.fullmatch(f">=({VERSION}) <({VERSION})", expr) if isinstance(expr, str) else None
    check(bounded, "invalid-range", f"{name} requires exact X.Y.Z or >=X.Y.Z <X.Y.Z")
    lo, hi = map(version, bounded.groups())
    check(lo < hi, "invalid-range", name)
    return name, lo, hi


def text_field(row, key, name):
    value = row.get(key)
    check(isinstance(value, str) and 1 <= len(value) <= 512 and value.strip()
          and value.isprintable(), "missing-" + key, name)


def validate(package, game, runtime):
    name = package["id"]
    kind = package.get("kind")
    check(type(package.get("api")) is int and package["api"] == 1, "unsupported-api", name)
    check(kind != "native", "executable-denied", name)
    check(isinstance(kind, str) and kind in PERMISSIONS, "unsupported-kind", name)
    check(package.get("permissions") == [PERMISSIONS[kind]], "permission-denied", name)
    for key in ("author", "rights"):
        text_field(package, key, name)
    fields(package, "api id version kind entry author rights dependencies source game runtime permissions assets", name)
    check(len(canonical(package)) <= 65536, "budget", name)
    check(package["runtime"] == runtime, "wrong-runtime", f"{name} requires UE {package['runtime']!r}")
    check(package["game"] == game, "wrong-game", f"{name} requires ModArena {package['game']!r}")
    check(matches(package["source"], r"local|https://github\.com/[A-Za-z0-9_-]{1,64}/[A-Za-z0-9_-][A-Za-z0-9_.-]{0,99}"),
          "invalid-source", name)
    entries = {"rules": (name + ".ini",), "conversion": ("DM", "TDM", "CTF"), "content": (name,)}
    check(package["entry"] in entries[kind], "unsupported-entry", name)
    expected = {"rules": [name + ".ini"], "conversion": [name + ".conversion.json"],
                "content": [name + "-LinuxServer.pak", name + "-Win64.pak"]}[kind]
    assets = package["assets"]
    check(isinstance(assets, list) and len(assets) == len(expected), "asset-set", name)
    for asset in assets:
        check(isinstance(asset, dict), "asset-set", name)
        text_field(asset, "rights", name)
        fields(asset, "path sha256 rights", "asset of " + name)
        check(asset["path"] in expected, "unsupported-asset", name)
        check(matches(asset["sha256"], HEX), "invalid-digest", name)
    check(sorted(a["path"] for a in assets) == expected, "asset-set", name)
    deps = package["dependencies"]
    check(isinstance(deps, list) and len(deps) <= 16, "dependency-limit", name)
    names = [requirement(ref)[0] for ref in deps]
    check(len(names) == len(set(names)), "duplicate-dependency", name)
    # Asset order has no meaning. Dependency order is the INI override order.
    return dict(package, assets=sorted(assets, key=lambda item: item["path"]))


def ordered(selection, root):
    result, heights, active = [], {}, set()

    def visit(key):
        check(key not in active, "cycle", selection[key]["id"])
        if key in heights:
            return heights[key]
        active.add(key)
        deps = selection[key]["dependencies"]
        height = 1 + max((visit(d["id"].lower()) for d in deps), default=0)
        check(height <= MAX_DEPTH, "depth-limit", selection[key]["id"])
        active.remove(key)
        heights[key] = height
        result.append(selection[key])
        return height

    visit(root)
    for package in result[:-1]:
        check(package["kind"] != "conversion", "nested-conversion", package["id"])
    return result


def choose(packages, root, game, runtime):
    index, spellings = {}, {}
    check(isinstance(packages, list) and len(packages) <= MAX_RECORDS, "budget", "Catalog size")
    for row in packages:
        check(isinstance(row, dict), "fields", "package")
        key = identity(row.get("id"))
        number = version(row.get("version"))
        versions = index.setdefault(key, {})
        check(spellings.setdefault(key, row["id"]) == row["id"] and number not in versions,
              "ambiguous-id", row["id"])
        versions[number] = row

    attempts = 0
    checked = {}

    def solve(selected, pending):
        nonlocal attempts
        while pending:
            ref, *pending = pending
            key, lo, hi = requirement(ref)
            label = ref["id"] + "@" + ref["version"]
            if key in selected:
                chosen = version(selected[key]["version"])
                check(chosen == lo or lo < chosen < hi, "version-conflict",
                      f"{label} conflicts with selected {selected[key]['version']}")
                continue
            check(len(selected) < MAX_PACKAGES, "package-limit", label)
            check(key in index, "missing-dependency", label)
            options = [v for v in sorted(index[key], reverse=True) if v == lo or lo < v < hi]
            check(options, "missing-version", label)
            failure = None
            for number in options:
                attempts += 1
                check(attempts <= MAX_SEARCH, "search-limit", label)
                try:
                    if (key, number) not in checked:
                        checked[key, number] = validate(index[key][number], game, runtime)
                    candidate = checked[key, number]
                    return solve({**selected, key: candidate}, candidate["dependencies"] + pending)
                except PlanError as exc:
                    # Backtrack only on ordinary compatibility and graph constraints.
                    # Never downgrade around a bad payload, permission or trust error.
                    if exc.code not in {"missing-version", "missing-dependency", "version-conflict",
                                        "wrong-game", "wrong-runtime", "cycle"}:
                        raise
                    failure = failure or exc
            raise failure
        return ordered(selected, root["id"].lower())

    return solve({}, [root])


def check_bytes(packages, objects):
    folder = local(objects, directory=True)
    checked = set()
    for row in packages:
        for asset in row["assets"]:
            digest = asset["sha256"]
            if digest in checked:
                continue
            try:
                path = local(folder / digest)
                with path.open("rb") as payload:
                    head = payload.read(4)
                    check(head, "empty-asset", asset["path"])
                    check(not head.startswith((b"MZ", b"\x7fELF", b"#!")), "executable-denied", asset["path"])
                    payload.seek(0)
                    actual = hashlib.file_digest(payload, "sha256").hexdigest()
            except FileNotFoundError as exc:
                raise PlanError("missing-asset", f"{asset['path']} {digest}") from exc
            check(actual == digest, "digest-mismatch", f"{asset['path']} expected {digest}, got {actual}")
            checked.add(digest)


def resolve(catalog, objects, game, runtime):
    """Return a detached plan. No changes to the catalog or local installation."""
    fields(catalog, "format root packages", "catalog")
    check(type(catalog["format"]) is int and catalog["format"] == 1, "unsupported-format", "catalog")
    version(game)
    version(runtime)
    root = catalog["root"]
    requirement(root, exact=True)
    rows = choose(catalog["packages"], root, game, runtime)
    check_bytes(rows, objects)
    plan = dict(format=1, game=game, runtime=runtime, packages=rows,
                root=dict(id=rows[-1]["id"], version=root["version"]))
    raw = canonical(plan)
    return dict(json.loads(raw), digest=hashlib.sha256(raw).hexdigest())


def verify(pin, digest, objects, game, runtime):
    """Require an independent digest and resolve exclusively from the pinned closure."""
    fields(pin, "format root packages game runtime digest", "pin")
    plan = {k: v for k, v in pin.items() if k != "digest"}
    check(matches(digest, HEX) and digest == pin["digest"] == hashlib.sha256(canonical(plan)).hexdigest(),
          "pin-mismatch", "Review the changed plan separately")
    check(game == pin["game"], "wrong-game", game)
    check(runtime == pin["runtime"], "wrong-runtime", runtime)
    catalog = {k: pin[k] for k in ("format", "root", "packages")}
    result = resolve(catalog, objects, game, runtime)
    check(result == pin, "invalid-pin", "Expected exactly the selected load order")
    return result


def changes(before, after):
    """Return review differences without mutating or upgrading a saved plan."""
    old = {p["id"].lower(): p for p in before["packages"]}
    new = {p["id"].lower(): p for p in after["packages"]}
    for key in sorted(old.keys() | new.keys()):
        if key not in old:
            yield f"add {key}@{new[key]['version']}"
        elif key not in new:
            yield f"remove {key}@{old[key]['version']}"
        else:
            diff = sorted(field for field in old[key] if old[key][field] != new[key][field])
            if diff:
                yield f"review {key} {old[key]['version']} -> {new[key]['version']} ({', '.join(diff)})"


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("action", choices=("review", "verify"))
    parser.add_argument("document", type=Path)
    parser.add_argument("--objects", type=Path, required=True)
    parser.add_argument("--game", required=True)
    parser.add_argument("--runtime", required=True)
    parser.add_argument("--previous", type=Path)
    parser.add_argument("--digest", help="Trusted plan digest, required with verify or --previous")
    args = parser.parse_args()
    target = (args.objects, args.game, args.runtime)
    document = read_document(args.document)
    if args.action == "verify":
        if args.previous or not args.digest:
            parser.error("verify requires --digest and no --previous")
        plan = verify(document, args.digest, *target)
    else:
        if (args.previous is None) != (args.digest is None):
            parser.error("supply --previous and --digest together")
        plan = resolve(document, *target)
        if args.previous:
            prior = verify(read_document(args.previous), args.digest, *target)
            for change in changes(prior, plan):
                print(change, file=sys.stderr)
    print(json.dumps(plan, sort_keys=True, indent=2))


if __name__ == "__main__":
    try:
        main()
    except (PlanError, OSError, RecursionError) as error:
        sys.exit(str(error))
