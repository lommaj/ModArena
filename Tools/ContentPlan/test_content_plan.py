"""WORKSHOP-4 offline checks. All package bytes are synthetic and temporary."""
import copy
from hashlib import sha256
import importlib.util
import itertools
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

FILE = Path(__file__).resolve().with_name("content_plan.py")
spec = importlib.util.spec_from_file_location("content_plan", FILE)
plans = importlib.util.module_from_spec(spec)
spec.loader.exec_module(plans)
TARGET = ("1.0.7", "5.9.0")
V1 = "1.0.0"


def ref(name, version=V1):
    return {"id": name, "version": version}


class PlanTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.path = Path(temp.name)
        self.client = self.path / "client" / "objects"
        self.server = self.path / "server" / "objects"
        for folder in self.client, self.server:
            folder.mkdir(parents=True)
        self.base = self.package("Shared", "content")
        self.left = self.package("Boost", "rules", [ref("Shared", ">=1.0.0 <2.0.0")])
        self.right = self.package("Glide", "rules", [ref("shared", ">=1.0.0 <2.0.0")])
        self.root = self.package("Switchback", "conversion", [ref("Boost"), ref("Glide")])
        self.catalog = dict(format=1, root=ref("Switchback"), packages=[self.root, self.right, self.left, self.base])

    def package(self, name, kind="rules", dependencies=None, version=V1):
        files = {"rules": {name + ".ini": b"[Arena]\nSpeed=960\n"},
                 "conversion": {name + ".conversion.json": b'{"mode":"CTF"}'},
                 # Byte fixtures, deliberately not mountable Unreal files.
                 "content": {name + "-" + p + ".pak": (p + version).encode()
                             for p in ("Win64", "LinuxServer")}}
        assets = []
        for path, raw in files[kind].items():
            digest = sha256(raw).hexdigest()
            for folder in self.client, self.server:
                (folder / digest).write_bytes(raw)
            assets.append(dict(path=path, rights="Synthetic fixture only", sha256=digest))
        entry = {"rules": name + ".ini", "conversion": "CTF", "content": name}[kind]
        return dict(api=1, id=name, version=version, kind=kind, entry=entry, author="ModArena",
                    rights="Original test data", source="local", runtime=TARGET[1], game=TARGET[0],
                    permissions=[plans.PERMISSIONS[kind]], assets=assets, dependencies=dependencies or [])

    def snapshot(self):
        return {str(f.relative_to(self.path)): sha256(f.read_bytes()).hexdigest()
                for f in self.path.rglob("*") if f.is_file()}

    def reject(self, code):
        prior = self.snapshot()
        catalog = copy.deepcopy(self.catalog)
        with self.assertRaises(plans.PlanError) as raised:
            plans.resolve(self.catalog, self.client, *TARGET)
        self.assertEqual(raised.exception.code, code)
        self.assertEqual(self.snapshot(), prior)
        self.assertEqual(self.catalog, catalog)

    def test_all_orders_agree_with_independent_stores(self):
        before = self.snapshot()
        pin = plans.resolve(self.catalog, self.client, *TARGET)
        self.assertEqual([row["id"] for row in pin["packages"]], ["Shared", "Boost", "Glide", "Switchback"])
        for ordering in itertools.permutations(self.catalog["packages"]):
            headers = [dict(reversed(list(item.items()))) for item in ordering]
            for package in headers:
                package["assets"] = list(reversed(package["assets"]))
            received = plans.resolve(dict(self.catalog, packages=headers), self.server, *TARGET)
            self.assertEqual(received, pin)
            self.assertEqual(plans.canonical(received), plans.canonical(pin))
        self.assertEqual(before, self.snapshot())

    def test_upstream_update_and_disappearance_do_not_move_pin(self):
        old = plans.resolve(self.catalog, self.client, *TARGET)
        trusted = old["digest"]
        upgrade = self.package("Shared", "content", version="1.10.0")
        self.catalog["packages"] += [upgrade, self.package("Shared", "content", version="1.9.0")]
        new = plans.resolve(self.catalog, self.server, *TARGET)
        self.assertEqual(new["packages"][0]["version"], "1.10.0")
        self.assertNotEqual(trusted, new["digest"])
        self.assertEqual(list(plans.changes(old, new)), ["review shared 1.0.0 -> 1.10.0 (assets, version)"])
        self.catalog["packages"].clear()
        self.left["author"] = "Changed"
        self.assertEqual(plans.verify(old, trusted, self.server, *TARGET), old)
        self.assertEqual(old["digest"], trusted)
        with self.assertRaisesRegex(plans.PlanError, "pin-mismatch"):
            plans.verify(new, trusted, self.server, *TARGET)

    def test_overlapping_ranges_backtrack_without_changing_load_precedence(self):
        self.catalog["packages"].append(self.package("Shared", "content", version="1.5.0"))
        self.right["dependencies"] = [ref("Shared", ">=1.0.0 <1.4.0")]
        pin = plans.resolve(self.catalog, self.client, *TARGET)
        self.assertEqual(pin["packages"][0]["version"], V1)
        self.root["dependencies"].reverse()
        revised = plans.resolve(self.catalog, self.client, *TARGET)
        self.assertEqual([p["id"] for p in revised["packages"]], ["Shared", "Glide", "Boost", "Switchback"])
        self.assertNotEqual(revised["digest"], pin["digest"])

    def test_version_failures_and_cycles(self):
        self.left["dependencies"] = [ref("Absent")]
        self.reject("missing-dependency")
        self.left["dependencies"] = [ref("Shared", "2.0.0")]
        self.reject("missing-version")
        self.catalog["packages"].append(self.package("Shared", "content", version="2.0.0"))
        self.left["dependencies"] = [ref("Shared", ">=2.0.0 <3.0.0")]
        self.reject("version-conflict")
        self.left["dependencies"] = [ref("Shared", ">=2.0.0 <2.0.0")]
        self.reject("invalid-range")
        self.left["dependencies"] = [ref("Switchback")]
        self.reject("cycle")

    def test_strict_fields_permissions_and_targets(self):
        cases = [
            ("runtime", "5.8.0", "wrong-runtime"), ("game", "1.0.6", "wrong-game"),
            ("api", True, "unsupported-api"), ("entry", "/Script/ModArena.Unreviewed", "unsupported-entry"),
            ("rights", " ", "missing-rights"), ("author", "", "missing-author"),
            ("source", "https://github.com/owner/repo?token=secret", "invalid-source"),
            ("permissions", [], "permission-denied"), ("permissions", ["select-playlist", "execute"], "permission-denied"),
            ("kind", "native", "executable-denied"), ("kind", "script", "unsupported-kind"),
            ("id", "../Switchback", "invalid-id"), ("version", "1.00.0", "invalid-version"),
            ("dependencies", [ref("Boost"), ref("boost")], "duplicate-dependency"),
        ]
        for field, value, code in cases:
            with self.subTest(field=field, value=value):
                current = self.root[field]
                self.root[field] = value
                self.reject(code)
                self.root[field] = current
        self.root["trusted"] = True
        self.reject("fields")
        del self.root["trusted"]
        del self.base["assets"][0]["rights"]
        self.reject("missing-rights")

    def test_digest_change_and_no_fallback_to_old_candidate(self):
        stable = plans.resolve(self.catalog, self.client, *TARGET)
        new = self.package("Shared", "content", version="1.1.0")
        self.catalog["packages"].append(new)
        path = self.client / new["assets"][0]["sha256"]
        path.write_bytes(b"changed upstream")
        self.reject("digest-mismatch")
        path.unlink()
        self.reject("missing-asset")
        self.assertEqual(plans.verify(stable, stable["digest"], self.client, *TARGET), stable)

    def test_never_accept_declared_code_or_path_redirection(self):
        asset = self.root["assets"][0]
        for name in ("Switchback.dll", "Switchback.uplugin", "../Switchback.conversion.json"):
            asset["path"] = name
            self.reject("unsupported-asset")
        asset["path"] = "Switchback.conversion.json"
        asset["sha256"] = "../untrusted"
        self.reject("invalid-digest")
        for prefix in (b"MZ", b"\x7fELF", b"#!"):
            asset["sha256"] = sha256(prefix).hexdigest()
            (self.client / asset["sha256"]).write_bytes(prefix)
            self.reject("executable-denied")

    def test_ambiguity_depth_and_resource_limits(self):
        self.catalog["packages"].append(self.package("SHARED", version="2.0.0"))
        self.reject("ambiguous-id")
        self.catalog["packages"][-1] = copy.deepcopy(self.base)
        self.reject("ambiguous-id")
        self.catalog["packages"].pop()
        self.root["dependencies"] = [ref(f"Tree{i}") for i in range(17)]
        self.reject("dependency-limit")
        self.root["dependencies"] = [ref("Tree0")]
        for i in range(16):
            self.catalog["packages"].append(self.package(f"Tree{i}", dependencies=[ref(f"Tree{i+1}")] if i < 15 else []))
        self.reject("depth-limit")

    def test_repin_metadata_and_integrity(self):
        pin = plans.resolve(self.catalog, self.client, *TARGET)
        for key, value in (("author", "Other"), ("rights", "Another license"),
                           ("source", "https://github.com/Fixture/Switchback")):
            self.root[key] = value
            new = plans.resolve(self.catalog, self.client, *TARGET)
            self.assertNotEqual(pin["digest"], new["digest"])
            with self.assertRaisesRegex(plans.PlanError, "pin-mismatch"):
                plans.verify(new, pin["digest"], self.server, *TARGET)
        pin["packages"][0]["assets"][0]["rights"] = "Altered"
        with self.assertRaisesRegex(plans.PlanError, "pin-mismatch"):
            plans.verify(pin, pin["digest"], self.client, *TARGET)

    def test_cli_pin_replay_and_malformed_catalog(self):
        request = self.path / "request.json"
        lock = self.path / "reviewed.json"
        request.write_text(json.dumps(self.catalog), encoding="utf-8")
        def run(action, source, store, *args):
            return subprocess.run([sys.executable, "-I", "-B", FILE, action, source, "--objects", store,
                                   "--game", TARGET[0], "--runtime", TARGET[1], *args],
                                  capture_output=True, check=False)
        review = run("review", request, self.client)
        self.assertEqual(review.returncode, 0, review.stderr)
        lock.write_bytes(review.stdout)
        digest = json.loads(review.stdout)["digest"]
        request.write_bytes(b'{"format":1,"format":1}')
        before = self.snapshot()
        rejected = run("review", request, self.client)
        self.assertNotEqual(rejected.returncode, 0)
        self.assertIn(b"duplicate-field", rejected.stderr)
        self.assertFalse(rejected.stdout)
        verified = run("verify", lock, self.server, "--digest", digest)
        self.assertEqual(verified.returncode, 0, verified.stderr)
        self.assertEqual(review.stdout, verified.stdout)
        self.assertEqual(before, self.snapshot())

    def test_example_is_reproducible(self):
        sample = FILE.parent / "example"
        plan = plans.resolve(plans.read_document(sample / "catalog.json"), sample / "objects", *TARGET)
        self.assertEqual(plan["digest"], "0895b6bf2d9e5ea315d5cccf60276d556c231938f4663a6cb9378b82bae0a73c")
        self.assertEqual([p["id"] for p in plan["packages"]], ["Stride", "Glide", "Classic", "Switchback"])

    def test_no_hidden_modes_or_untrusted_transitive_code(self):
        self.catalog["packages"].append(self.package("Unrelated", "conversion"))
        self.left["dependencies"] = [ref("Unrelated")]
        self.reject("nested-conversion")
        self.catalog["packages"][-1]["kind"] = "native"
        self.reject("executable-denied")

    def test_rehashed_invalid_order_and_forged_metadata(self):
        pin = plans.resolve(self.catalog, self.client, *TARGET)
        with self.assertRaisesRegex(plans.PlanError, "wrong-game"):
            plans.verify(pin, pin["digest"], self.client, "1.0.8", TARGET[1])
        pin["packages"].reverse()
        pin.pop("digest")
        pin["digest"] = sha256(plans.canonical(pin)).hexdigest()
        with self.assertRaisesRegex(plans.PlanError, "invalid-pin"):
            plans.verify(pin, pin["digest"], self.client, *TARGET)


if __name__ == "__main__":
    unittest.main()
