"""Export a reviewed local numeric preset to the existing ModInbox review workflow."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import sys

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("plan_store", HERE / "plan_store.py")
store = importlib.util.module_from_spec(spec)
spec.loader.exec_module(store)
p = store.plan


def settings(text, schema):
    lines = text.strip().splitlines()
    p.check(len(lines) > 1 and lines[0] == "[Arena]", "invalid-rules", "Expected [Arena]")
    result = {}
    for line in lines[1:]:
        key, _, raw = line.partition("=")
        p.check(key in schema and key not in result and
                re.fullmatch(r"(0|[1-9][0-9]{0,4})(\.[0-9]{1,6})?", raw), "invalid-rule", line)
        value = json.loads(raw)
        bounds = schema[key]
        p.check(bounds["type"] != "integer" or type(value) is int, "expected-integer", key)
        p.check(bounds["minimum"] <= value <= bounds["maximum"], "out-of-range", key)
        result[key] = value
    return result


def recipe(root, digest, game, runtime):
    p.check(store.selection(root)["current"] == digest, "selection-changed", "Review selection")
    pin = store.stored(root, digest, game, runtime)
    spec = p.read_document(HERE.parents[1] / "Mods" / "profile.schema.json")["properties"]
    leaf = pin["packages"][-1]
    name = leaf["id"]
    p.check(not re.match(r"Community_|(?:Foundry|Orbit|Surge|SaltRun|CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9])$",
                         name, re.I), "reserved-id", name)
    notices = {}
    rules = {}
    mode = None
    for row in pin["packages"]:
        # Existing recipe API 1 has one author and no mechanism for mounting
        # assets, activating a playlist, or validating remote package origins.
        p.check(row["author"] == leaf["author"] and row["source"] == "local",
                "requires-full-review", row["id"])
        p.check(row["kind"] in ("conversion", "rules"), "unsupported-content", row["id"])
        item, = row["assets"]
        notices[row["rights"]] = notices[item["rights"]] = True
        path = p.local(root / "objects" / item["sha256"])
        with path.open("rb") as src:
            data = src.read(65537)
        p.check(len(data) <= 65536 and hashlib.sha256(data).hexdigest() == item["sha256"],
                "payload-changed", row["id"])
        text = data.decode("utf-8-sig")
        if row["kind"] == "conversion":
            mode = row["entry"]
            p.check(json.loads(text, object_pairs_hook=p.unique) == {"mode": mode},
                    "unsupported-playlist", row["id"])
        else:
            rules.update(settings(text, spec["rules"]["properties"]))
    p.check(rules, "empty-rules", name)
    notices["Plan SHA-256 " + digest] = True
    if mode:
        notices["Select " + mode + " in match setup."] = True
    rights = " ".join(notices)
    p.check(len(rights.encode("utf-16-le")) <= 1024 and len(leaf["author"].encode("utf-16-le")) <= 1024,
            "notice-too-long", "Cannot preserve all notices in recipe API 1")
    return dict(api=1, id=name, version=leaf["version"], author=leaf["author"], rights=rights,
                dependencies=[], rules=rules)


def export(root, digest, game, runtime, inbox):
    with store.writer(root):
        result = recipe(root, digest, game, runtime)
        data = p.canonical(result)
        p.check(len(data) <= 65536, "budget", result["id"])
        folder = p.local(inbox, directory=True)
        p.check(folder.name == "ModInbox", "wrong-folder", folder)
        names = {result["id"].lower() + ext for ext in (".json", ".profile.json")}
        p.check(not any(f.name.lower() in names for f in folder.iterdir()), "existing-file", result["id"])
        target = folder / (result["id"] + ".json")
        with target.open("xb") as f:
            f.write(data)
        return target


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    cli.add_argument("root", type=Path)
    cli.add_argument("--digest", required=True)
    cli.add_argument("--game", required=True)
    cli.add_argument("--runtime", required=True)
    cli.add_argument("--inbox", type=Path, required=True, help="Existing ModInbox directory")
    args = cli.parse_args()
    try:
        print(export(args.root, args.digest, args.game, args.runtime, args.inbox))
    except (OSError, ValueError, RecursionError) as exc:
        sys.exit(str(exc))
