"""Compare two independently pinned local plans. No trust, install or join side effects."""
import argparse
import importlib.util
import json
from pathlib import Path
from typing import NamedTuple

# Load only the adjacent implementation, also in Python's isolated mode.
_spec = importlib.util.spec_from_file_location("content_plan", Path(__file__).with_name("content_plan.py"))
plans = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(plans)


class Pin(NamedTuple):
    document: Path
    objects: Path
    digest: str  # From an independent review, never the document itself.


def _review(pin, game, runtime):
    return plans.verify(plans.read_document(pin.document), pin.digest, pin.objects, game, runtime)


def _differences(client, host):
    # Match references by normalized ID, but report spelling changes too. The
    # signed-off declarations, including their casing, contribute to the pin.
    local = {plans.identity(row["id"]): row for row in client["packages"]}
    required = {plans.identity(row["id"]): row for row in host["packages"]}
    root = host["root"]["id"]
    if client["root"] != host["root"]:
        yield dict(code="root", id=root, field="root", client=client["root"], host=host["root"],
                   retry="Choose the reviewed host root and exact version, then compare again.")

    # Compare relative order of common IDs. Inserting one absent dependency
    # must not label every following package as reordered.
    left = [key for key in local if key in required]
    right = [key for key in required if key in local]
    if left != right:
        yield dict(code="load-order", id=root, field="packages", client=left, host=right,
                   retry="Review dependency precedence and resolve in the host's declared order.")

    for key in sorted(local.keys() | required.keys()):
        a, b = local.get(key), required.get(key)
        label = (b or a)["id"]
        version_info = dict(id=label, clientVersion=a and a["version"], hostVersion=b and b["version"])
        if not a or not b:
            yield dict(**version_info, code="missing" if b else "extra", field="package",
                       client=a, host=b,
                       retry=("Review the required package and its dependencies before selecting it locally."
                              if b else "Select a plan without this extra package. Keep other installs intact."))
            continue

        for field in sorted(a):
            if a[field] == b[field]:
                continue
            # The resolver canonicalizes asset order, and fixes the allowed
            # filenames per package kind. Point at the exact differing bytes
            # or rights, even when the package version did not change.
            if field == "assets" and a["kind"] == b["kind"]:
                for old, new in zip(a[field], b[field], strict=True):
                    for attribute in sorted(old):
                        if old[attribute] != new[attribute]:
                            yield dict(**version_info, code="asset", field=f"assets[{new['path']}].{attribute}",
                                       client=old[attribute], host=new[attribute],
                                       retry="Recheck the asset, its source, rights and SHA-256 before repinning.")
                continue
            advice = {
                "version": "Review the required exact version and resolve its dependencies again.",
                "permissions": "Review the new permission separately. Decline if you do not trust it.",
                "dependencies": "Review dependency IDs, version constraints and override order.",
                "id": "Review the exact package ID spelling and matching entry names.",
            }
            yield dict(**version_info, code="changed", field=field, client=a[field], host=b[field],
                       retry=advice.get(field, "Review this changed declaration before accepting a new pin."))


def compare(client: Pin, host: Pin, game: str, runtime: str):
    """Never compare unverified inputs or derive approval from a host advertisement."""
    verified = {}
    failures = []
    for side, pin in (("client", client), ("host", host)):
        try:
            verified[side] = _review(pin, game, runtime)
        except plans.PlanError as error:
            failures.append(dict(side=side, code=error.code, detail=str(error)))
        except OSError:
            failures.append(dict(side=side, code="unreadable", detail="Check the local pin and object directory."))
        except (ValueError, RecursionError):
            failures.append(dict(side=side, code="invalid-document", detail="Cannot canonicalize this local pin."))
    if failures:
        return dict(status="unverified", failures=failures,
                    retry="Stop. Restore the separately reviewed pin and matching objects for each failed side. "
                          "Check the game and runtime targets. Never copy a digest from the received document.")

    a, b = verified["client"], verified["host"]
    differences = list(_differences(a, b))
    # Fail closed even if a later plan format gains fields the reporter hasn't
    # learned to describe. A sequence or metadata difference matters in full.
    if not differences and plans.canonical(a) != plans.canonical(b):
        differences.append(dict(code="plan", field="digest", client=a["digest"], host=b["digest"],
                                retry="Review both complete plans with a compatible comparison tool."))
    if differences:
        return dict(status="mismatch", differences=differences,
                    retry="Keep the current installation. Review any changes locally, verify the corrected "
                          "plan against an independent digest and run this comparison again.")
    return dict(status="match", root=b["root"], digest=b["digest"], packages=len(b["packages"]))


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    for side in ("client", "host"):
        parser.add_argument(f"--{side}", type=Path, required=True, metavar="PIN")
        parser.add_argument(f"--{side}-objects", type=Path, required=True, metavar="DIRECTORY")
        parser.add_argument(f"--{side}-digest", required=True, metavar="REVIEWED_SHA256")
    parser.add_argument("--game", required=True)
    parser.add_argument("--runtime", required=True)
    args = parser.parse_args()
    result = compare(Pin(args.client, args.client_objects, args.client_digest),
                     Pin(args.host, args.host_objects, args.host_digest), args.game, args.runtime)
    print(json.dumps(result, ensure_ascii=True, sort_keys=True, indent=2))
    return {"match": 0, "mismatch": 1, "unverified": 2}[result["status"]]


if __name__ == "__main__":
    raise SystemExit(main())
