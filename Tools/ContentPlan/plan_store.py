"""Offline reviewed data store. Its selection is separate from UE's running game."""
import argparse
import hashlib
from contextlib import contextmanager
import importlib.util
import os
from pathlib import Path
import shutil
import sys
from tempfile import NamedTemporaryFile

spec = importlib.util.spec_from_file_location("content_plan", Path(__file__).with_name("content_plan.py"))
plan = importlib.util.module_from_spec(spec)
spec.loader.exec_module(plan)

SIGNATURE = b"ModArena offline package selection 1\n"
EMPTY = "none"


def initialize(root):
    # Never overlay a user's existing game or profile directory.
    plan.local(root.parent, directory=True)
    plan.check(root.name not in ("", ".", ".."), "unsafe-path", root)
    root.mkdir(mode=0o700, exist_ok=False)
    for name in ("objects", "plans"):
        (root / name).mkdir()
    (root / "selection.json").write_bytes(plan.canonical(dict(current=EMPTY, previous=EMPTY)))
    (root / "store.id").write_bytes(SIGNATURE)


def validate_id(value, empty=False):
    plan.check((empty and value == EMPTY) or plan.matches(value, plan.HEX), "invalid-digest", value)


@contextmanager
def writer(root):
    # The OS releases this lock even if a staging process is interrupted.
    with plan.local(root / "store.id").open("r+b") as marker:
        if os.name == "nt":
            import msvcrt
            msvcrt.locking(marker.fileno(), msvcrt.LK_NBLCK, 1)
        else:
            import fcntl
            fcntl.flock(marker.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
        plan.check(marker.read(len(SIGNATURE) + 1) == SIGNATURE, "invalid-store", root)
        for name in ("objects", "plans"):
            plan.local(root / name, directory=True)
        yield


def selection(root):
    state = plan.read_document(root / "selection.json")
    plan.fields(state, "current previous", "selection")
    for value in state.values():
        validate_id(value, empty=True)
    return state


def publish(target, write):
    # One directory, one filesystem. Never truncate an active pin or object.
    with NamedTemporaryFile(dir=target.parent, prefix=".writing-", delete=False) as tmp:
        work = Path(tmp.name)
        try:
            write(tmp)
            tmp.flush()
            os.fsync(tmp.fileno())
            tmp.close()
            os.replace(work, target)
        finally:
            tmp.close()
            work.unlink(missing_ok=True)


def stored(root, digest, game, runtime):
    validate_id(digest)
    document = plan.read_document(root / "plans" / (digest + ".json"))
    return plan.verify(document, digest, root / "objects", game, runtime)


def stage(root, document, digest, source, game, runtime):
    reviewed = plan.verify(plan.read_document(document), digest, source, game, runtime)
    with writer(root):
        for row in reviewed["packages"]:
            for item in row["assets"]:
                key = item["sha256"]
                dest = root / "objects" / key
                if os.path.lexists(dest):
                    plan.local(dest)
                    continue
                with plan.local(source / key).open("rb") as src:
                    def copy(out):
                        shutil.copyfileobj(src, out, 1024 * 1024)
                        out.flush()
                        out.seek(0)
                        actual = hashlib.file_digest(out, "sha256").hexdigest()
                        plan.check(actual == key, "digest-mismatch", key)
                    publish(dest, copy)
        # Verify the target store independently, including any deduplicated files.
        plan.verify(reviewed, digest, root / "objects", game, runtime)
        pin = root / "plans" / (digest + ".json")
        if not os.path.lexists(pin):
            publish(pin, lambda f: f.write(plan.canonical(reviewed)))
        return stored(root, digest, game, runtime)


def select(root, expected, approved, game, runtime, rollback=False):
    validate_id(expected, empty=True)
    validate_id(approved)
    with writer(root):
        state = selection(root)
        plan.check(expected == state["current"], "selection-changed", "Repeat the comparison")
        plan.check(approved != expected, "already-selected", approved)
        if rollback:
            plan.check(approved == state["previous"], "not-previous", approved)
        elif expected != EMPTY:
            stored(root, expected, game, runtime)
        stored(root, approved, game, runtime)
        next_state = dict(current=approved, previous=expected)
        publish(root / "selection.json", lambda f: f.write(plan.canonical(next_state)))
        return next_state


def main():
    cli = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    cli.add_argument("root", type=Path)
    actions = cli.add_subparsers(dest="action", required=True)
    actions.add_parser("init")
    for name in ("status", "stage", "select", "rollback"):
        sub = actions.add_parser(name, allow_abbrev=False)
        sub.add_argument("--game", required=True)
        sub.add_argument("--runtime", required=True)
        if name != "status":
            sub.add_argument("--digest", required=True, help="Independently approved plan hash")
        if name == "stage":
            sub.add_argument("pin", type=Path)
            sub.add_argument("--objects", type=Path, required=True)
        if name in ("select", "rollback"):
            sub.add_argument("--expect", required=True, help="Current hash, or none for a new store")
    args = cli.parse_args()
    root = args.root
    if args.action == "init":
        initialize(root)
        return
    target = args.game, args.runtime
    if args.action == "stage":
        result = stage(root, args.pin, args.digest, args.objects, *target)
        print("Staged for offline review", result["digest"])
    elif args.action == "status":
        with writer(root):
            state = selection(root)
            print(plan.canonical(state).decode())
            if state["current"] != EMPTY:
                pin = stored(root, state["current"], *target)
                for row in pin["packages"]:
                    print(row["id"], row["version"], row["kind"])
    else:
        result = select(root, args.expect, args.digest, *target, rollback=args.action == "rollback")
        print(plan.canonical(result).decode())


if __name__ == "__main__":
    try:
        main()
    except (plan.PlanError, OSError, RecursionError) as error:
        sys.exit(str(error))
