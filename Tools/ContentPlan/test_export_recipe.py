import hashlib
import importlib.util
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("export_recipe", HERE / "export_recipe.py")
app = importlib.util.module_from_spec(spec)
spec.loader.exec_module(app)
p = app.p
TARGET = ("1.0.7", "5.9.0")


class ExportTests(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name) / "Review"
        self.inbox = self.root.parent / "ModInbox"
        self.inbox.mkdir()
        self.objects = self.root.parent / "objects"
        self.objects.mkdir()
        for src in (HERE / "example" / "objects").iterdir():
            (self.objects / src.name).write_bytes(src.read_bytes())
        self.catalog = p.read_document(HERE / "example" / "catalog.json")
        app.store.initialize(self.root)

    def stage(self):
        pin = p.resolve(self.catalog, self.objects, *TARGET)
        digest = pin["digest"]
        doc = self.root.parent / "pin.json"
        doc.write_bytes(p.canonical(pin))
        app.store.stage(self.root, doc, digest, self.objects, *TARGET)
        app.store.select(self.root, "none", digest, *TARGET)
        return digest

    def test_example(self):
        key = self.stage()
        path = app.export(self.root, key, *TARGET, self.inbox)
        data = json.loads(path.read_bytes())
        self.assertEqual(data["rules"], {"Speed": 930, "Goal": 5, "Gravity": 1.3})
        self.assertIn("CTF", data["rights"])
        self.assertIn(key, data["rights"])
        self.assertEqual(path.name, "Switchback.json")
        with self.assertRaisesRegex(p.PlanError, "existing-file"):
            app.export(self.root, key, *TARGET, self.inbox)

    def test_reject_changed_pin(self):
        self.stage()
        with self.assertRaisesRegex(p.PlanError, "selection-changed"):
            app.export(self.root, "b"*64, *TARGET, self.inbox)
        self.assertFalse(list(self.inbox.iterdir()))

    def test_reject_mixed_credits(self):
        self.catalog["packages"][1]["author"] = "Another author"
        with self.assertRaisesRegex(p.PlanError, "requires-full-review"):
            app.export(self.root, self.stage(), *TARGET, self.inbox)

    def test_reject_unrepresentable_conversion(self):
        blob = b'{"mode":"CTF","custom":true}'
        key = hashlib.sha256(blob).hexdigest()
        self.catalog["packages"][0]["assets"][0]["sha256"] = key
        (self.objects / key).write_bytes(blob)
        with self.assertRaisesRegex(p.PlanError, "unsupported-playlist"):
            app.export(self.root, self.stage(), *TARGET, self.inbox)

    def test_reject_unknown_overrides(self):
        schema = p.read_document(HERE.parents[1] / "Mods" / "profile.schema.json")["properties"]["rules"]["properties"]
        for line in ("Goal=1\nGoal=2", "Fov=190", "Goal=1.5", "Other=1", "Goal=100",
                     "Speed=NaN", "Speed=1e3", "Gravity=1;exec", "Goal=10\n[Other]"):
            with self.subTest(line=line), self.assertRaises(p.PlanError):
                app.settings("[Arena]\n" + line, schema)


if __name__ == "__main__":
    unittest.main()
