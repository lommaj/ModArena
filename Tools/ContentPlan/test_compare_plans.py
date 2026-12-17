"""Read-only WORKSHOP-4 plan decisions against isolated client and host inventories."""
import copy
from hashlib import sha256
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

FILE = Path(__file__).resolve().with_name("compare_plans.py")
spec = importlib.util.spec_from_file_location("compare_plans", FILE)
audit = importlib.util.module_from_spec(spec)
spec.loader.exec_module(audit)
plans = audit.plans
EXAMPLE = FILE.parent / "example"
TARGET = ("1.0.7", "5.9.0")


def package(catalog, name):
    return next(row for row in catalog["packages"] if row["id"] == name)


class ComparisonTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name) / "two isolated inventories"
        self.catalog = plans.read_document(EXAMPLE / "catalog.json")
        for side in ("client", "host"):
            shutil.copytree(EXAMPLE / "objects", self.objects(side))
            for leaf in ("active.pin", "unrelated.ini", "built-in.pak"):
                (self.root / side / leaf).write_bytes((side + leaf).encode())
        self.host = self.pin("host", self.catalog)

    def objects(self, side):
        return self.root / side / "objects"

    def payload(self, side, data):
        digest = sha256(data).hexdigest()
        (self.objects(side) / digest).write_bytes(data)
        return digest

    def pin(self, side, catalog):
        plan = plans.resolve(catalog, self.objects(side), *TARGET)
        return self.save(side, plan)

    def save(self, side, plan):
        document = self.root / side / "review.pin"
        document.write_bytes(plans.canonical(plan))
        return audit.Pin(document, self.objects(side), plan["digest"])

    def snapshot(self):
        return {str(p.relative_to(self.root)): sha256(p.read_bytes()).digest() if p.is_file() else None
                for p in self.root.rglob("*")}

    def check(self, client, expected, host=None, cli=False):
        host = host or self.host
        before = self.snapshot()
        result = audit.compare(client, host, *TARGET)
        self.assertEqual(expected, result["status"])
        self.assertEqual(result, audit.compare(client, host, *TARGET))
        if expected != "match":
            self.assertTrue(result["retry"])
            self.assertNotIn("digest", result)
        if expected == "mismatch":
            self.assertTrue(all(change["retry"] for change in result["differences"]))
        if cli:
            argv = [sys.executable, "-I", "-B", str(FILE), "--game", TARGET[0], "--runtime", TARGET[1]]
            for side, pin in (("host", host), ("client", client)):
                argv.extend([f"--{side}", str(pin.document), f"--{side}-objects", str(pin.objects),
                             f"--{side}-digest", pin.digest])
            proc = subprocess.run(argv, capture_output=True, timeout=20)
            self.assertEqual({"match": 0, "mismatch": 1, "unverified": 2}[expected], proc.returncode, proc.stderr)
            self.assertEqual(json.loads(proc.stdout), result)
            self.assertFalse(proc.stderr)
        self.assertEqual(before, self.snapshot())
        return result

    def test_reordered_catalog_same_selected_closure(self):
        self.catalog["packages"].reverse()
        result = self.check(self.pin("client", self.catalog), "match", cli=True)
        self.assertEqual(result["digest"], self.host.digest)
        self.assertEqual(result["packages"], 4)
        self.assertEqual(result["root"], self.catalog["root"])

    def test_missing_extra_and_explicit_corrected_retry(self):
        partial = copy.deepcopy(self.catalog)
        package(partial, "Switchback")["dependencies"].pop()
        client = self.pin("client", partial)
        result = self.check(client, "mismatch", cli=True)
        changes = result["differences"]
        self.assertEqual([(c["id"], c["field"]) for c in changes],
                         [("Classic", "package"), ("Switchback", "dependencies")])
        self.assertEqual(changes[0]["code"], "missing")
        self.assertEqual(changes[0]["hostVersion"], "1.0.0")
        self.assertIsNone(changes[0]["clientVersion"])
        extra = self.check(self.host, "mismatch", client)["differences"][0]
        self.assertEqual((extra["id"], extra["clientVersion"], extra["code"]), ("Classic", "1.0.0", "extra"))
        # Only the fixture owner may replace a pin after separate review.
        corrected = self.pin("client", self.catalog)
        self.assertEqual(self.check(client, "unverified")["failures"][0]["code"], "pin-mismatch")
        self.check(corrected, "match")

    def test_required_exact_version_and_range_declarations(self):
        package(self.catalog, "Classic")["version"] = "1.1.0"
        package(self.catalog, "Switchback")["dependencies"][1]["version"] = "1.1.0"
        changes = self.check(self.pin("client", self.catalog), "mismatch")["differences"]
        self.assertEqual([(c["field"], c["id"]) for c in changes],
                         [("version", "Classic"), ("dependencies", "Switchback")])
        self.assertEqual((changes[0]["clientVersion"], changes[0]["hostVersion"]), ("1.1.0", "1.0.0"))
        self.assertEqual(changes[1]["host"][1], {"id": "Classic", "version": "1.0.0"})

    def test_new_permission_needs_review_even_when_valid(self):
        row = package(self.catalog, "Stride")
        row.update(kind="content", entry="Stride", permissions=["cooked-content"], assets=[
            dict(path="Stride-" + platform + ".pak", rights="Inert test data",
                 sha256=self.payload("client", platform.encode())) for platform in ("Win64", "LinuxServer")])
        differences = self.check(self.pin("client", self.catalog), "mismatch")["differences"]
        self.assertEqual([c["field"] for c in differences], ["assets", "entry", "kind", "permissions"])
        permission = differences[-1]
        self.assertEqual((permission["client"], permission["host"]), (["cooked-content"], ["numeric-rules"]))
        self.assertIn("Decline", permission["retry"])

    def test_invalid_permission_and_executable_never_compared(self):
        client = self.pin("client", self.catalog)
        for name, value, code in (("permissions", ["native"], "permission-denied"),
                                  ("kind", "native", "executable-denied")):
            forged = plans.read_document(client.document)
            del forged["digest"]
            package(forged, "Stride")[name] = value
            # Even externally pinned metadata may not override resolver policy.
            bad = self.save("host", dict(forged, digest=sha256(plans.canonical(forged)).hexdigest()))
            result = self.check(client, "unverified", bad)
            self.assertNotIn("differences", result)
            self.assertEqual((result["failures"][0]["side"], result["failures"][0]["code"]), ("host", code))

    def test_same_version_payload_metadata_and_rights(self):
        row = package(self.catalog, "Glide")
        row.update(source="https://github.com/example/glide", author="Alternate", rights="Local evaluation")
        digest = self.payload("client", b"Speed=914\n")
        row["assets"][0].update(sha256=digest, rights="New declaration")
        differences = self.check(self.pin("client", self.catalog), "mismatch")["differences"]
        self.assertEqual([c["field"] for c in differences],
                         ["assets[Glide.ini].rights", "assets[Glide.ini].sha256", "author", "rights", "source"])
        self.assertEqual(differences[1]["client"], digest)
        self.assertNotEqual(differences[1]["host"], digest)
        self.assertTrue(all(c["hostVersion"] == c["clientVersion"] for c in differences))

    def test_mixed_case_pairs_one_identity_but_preserves_pin_spelling(self):
        row = package(self.catalog, "Stride")
        row.update(id="sTRIDE", entry="sTRIDE.ini")
        row["assets"][0]["path"] = "sTRIDE.ini"
        changes = self.check(self.pin("client", self.catalog), "mismatch")["differences"]
        self.assertEqual({c["id"] for c in changes}, {"Stride"})
        self.assertEqual([c["field"] for c in changes], ["assets[Stride.ini].path", "entry", "id"])
        self.assertEqual((changes[-1]["client"], changes[-1]["host"]), ("sTRIDE", "Stride"))

    def test_order_and_changed_root(self):
        package(self.catalog, "Switchback")["dependencies"].reverse()
        changes = self.check(self.pin("client", self.catalog), "mismatch")["differences"]
        self.assertEqual(changes[0]["code"], "load-order")
        self.assertEqual(changes[0]["host"], ["stride", "glide", "classic", "switchback"])
        self.catalog["root"] = dict(id="gLiDe", version="1.0.0")
        root = self.check(self.pin("client", self.catalog), "mismatch")["differences"][0]
        self.assertEqual((root["code"], root["client"]["id"], root["host"]["id"]), ("root", "Glide", "Switchback"))

    def test_independent_pins_and_target_mismatch(self):
        client = self.pin("client", self.catalog)
        result = self.check(client._replace(digest="0" * 64), "unverified",
                            self.host._replace(digest="f" * 64), cli=True)
        self.assertEqual([(f["side"], f["code"]) for f in result["failures"]],
                         [("client", "pin-mismatch"), ("host", "pin-mismatch")])
        for game, runtime, code in (("1.0.6", TARGET[1], "wrong-game"), (TARGET[0], "5.8.0", "wrong-runtime")):
            before = self.snapshot()
            result = audit.compare(client, self.host, game, runtime)
            self.assertEqual([f["code"] for f in result["failures"]], [code, code])
            self.assertEqual(before, self.snapshot())

    def test_damaged_object_on_each_side_and_unreadable_pin(self):
        client = self.pin("client", self.catalog)
        digest = package(self.catalog, "Glide")["assets"][0]["sha256"]
        (self.objects("client") / digest).unlink()
        (self.objects("host") / digest).write_bytes(b"changed")
        result = self.check(client, "unverified")
        self.assertEqual([(f["side"], f["code"]) for f in result["failures"]],
                         [("client", "missing-asset"), ("host", "digest-mismatch")])
        self.assertIn("Glide.ini", result["failures"][1]["detail"])
        self.host.document.unlink()
        client.document.write_bytes(b'{"format":1,"format":2}')
        result = self.check(client, "unverified")
        self.assertEqual([f["code"] for f in result["failures"]], ["duplicate-field", "unreadable"])


if __name__ == "__main__":
    unittest.main()
