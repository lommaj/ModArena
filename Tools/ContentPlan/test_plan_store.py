"""Check recovery against a temporary store and the original offline example."""
from hashlib import sha256
import importlib.util
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("plan_store", HERE / "plan_store.py")
store = importlib.util.module_from_spec(spec)
spec.loader.exec_module(store)
p = store.plan
TARGET = ("1.0.7", "5.9.0")


class StoreTests(unittest.TestCase):
    def setUp(self):
        scratch = TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.base = Path(scratch.name)
        self.root = self.base / "store"
        self.src = self.base / "objects"
        shutil.copytree(HERE / "example" / "objects", self.src)
        catalog = p.read_document(HERE / "example" / "catalog.json")
        self.old, self.new = self.base / "one.json", self.base / "two.json"
        old = p.resolve(catalog, self.src, *TARGET)
        self.old.write_bytes(p.canonical(old))
        catalog["root"]["version"] = catalog["packages"][0]["version"] = "1.1.0"
        catalog["packages"][0]["entry"] = "TDM"
        payload = b'{"mode":"TDM"}'
        key = sha256(payload).hexdigest()
        (self.src / key).write_bytes(payload)
        catalog["packages"][0]["assets"][0]["sha256"] = key
        new = p.resolve(catalog, self.src, *TARGET)
        self.new.write_bytes(p.canonical(new))
        self.a, self.b = old["digest"], new["digest"]
        store.initialize(self.root)
        store.stage(self.root, self.old, self.a, self.src, *TARGET)
        store.select(self.root, "none", self.a, *TARGET)
        self.state = self.root / "selection.json"
        self.before = self.state.read_bytes()

    def command(self, *args):
        return [sys.executable, "-I", "-B", str(HERE / "plan_store.py"), str(self.root), *args,
                "--game", TARGET[0], "--runtime", TARGET[1]]

    def assert_restarted(self, digest):
        result = subprocess.run(self.command("status"), capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('"current":"' + digest + '"', result.stdout)

    def test_offline_switch_and_restore(self):
        subprocess.run(self.command("stage", str(self.new), "--objects", str(self.src), "--digest", self.b),
                       capture_output=True, check=True)
        self.assertEqual(self.state.read_bytes(), self.before)
        self.src.rename(self.base / "disconnected")
        self.assert_restarted(self.a)
        for op, prior, target in (("select", self.a, self.b), ("rollback", self.b, self.a)):
            subprocess.run(self.command(op, "--expect", prior, "--digest", target),
                           capture_output=True, check=True)
            self.assert_restarted(target)
        self.assertEqual(len(list((self.root / "objects").iterdir())), 5)

    def test_hard_exit_before_replace(self):
        # Kill a writer exactly at the replacement boundary. No finally block can run.
        prefix = """import os,runpy,sys
sys.argv=sys.argv[1:]
os.replace=lambda *args:os._exit(53)
runpy.run_path(sys.argv[0],run_name='__main__')
"""
        for args in (("stage", str(self.new), "--objects", str(self.src), "--digest", self.b),
                     ("select", "--expect", self.a, "--digest", self.b)):
            cmd = self.command(*args)
            result = subprocess.run(cmd[:3] + ["-c", prefix] + cmd[3:], capture_output=True)
            self.assertEqual(result.returncode, 53, result.stderr)
            self.assertEqual(self.state.read_bytes(), self.before)
            self.assert_restarted(self.a)
            store.stage(self.root, self.new, self.b, self.src, *TARGET)
        store.select(self.root, self.a, self.b, *TARGET)
        self.assert_restarted(self.b)

    def test_changed_trust_and_stale_selection(self):
        altered = p.read_document(self.new)
        altered["packages"][-1]["source"] = "https://github.com/Example/Other"
        self.new.write_bytes(p.canonical(altered))
        with self.assertRaisesRegex(p.PlanError, "pin-mismatch"):
            store.stage(self.root, self.new, self.b, self.src, *TARGET)
        with self.assertRaisesRegex(p.PlanError, "selection-changed"):
            store.select(self.root, "none", self.b, *TARGET)
        with self.assertRaisesRegex(p.PlanError, "not-previous"):
            store.select(self.root, self.a, self.b, *TARGET, rollback=True)
        self.assertEqual(self.state.read_bytes(), self.before)
        self.assert_restarted(self.a)

    def test_upgrade_failure_and_recheck(self):
        store.stage(self.root, self.new, self.b, self.src, *TARGET)
        with patch.object(os, "replace", side_effect=OSError("write failed")), self.assertRaises(OSError):
            store.select(self.root, self.a, self.b, *TARGET)
        self.assertEqual(self.state.read_bytes(), self.before)
        self.assert_restarted(self.a)
        entry = p.read_document(self.new)["packages"][-1]["assets"][0]["sha256"]
        (self.root / "objects" / entry).write_bytes(b"changed")
        with self.assertRaisesRegex(p.PlanError, "digest-mismatch"):
            store.select(self.root, self.a, self.b, *TARGET)
        self.assert_restarted(self.a)

    def test_changed_copy(self):
        def bad_copy(src, out, length):
            out.write(b"modified")
        with patch.object(shutil, "copyfileobj", bad_copy), self.assertRaisesRegex(p.PlanError, "digest-mismatch"):
            store.stage(self.root, self.new, self.b, self.src, *TARGET)
        self.assertEqual(len(list((self.root / "objects").iterdir())), 4)
        self.assert_restarted(self.a)

    def test_lock_and_unrelated_files(self):
        with self.assertRaises(FileExistsError):
            store.initialize(self.src)
        with store.writer(self.root):
            result = subprocess.run(self.command("select", "--expect", self.a, "--digest", self.b),
                                    capture_output=True, timeout=10)
            self.assertNotEqual(result.returncode, 0)
        self.assertEqual(self.state.read_bytes(), self.before)
        self.assert_restarted(self.a)


if __name__ == "__main__":
    unittest.main()
