"""Verify the agent-facing stdout contract and process exit codes."""

import json
from pathlib import Path
import subprocess
import tempfile
import unittest


PROJECT = Path(__file__).resolve().parents[1]
CLI = PROJECT / "tools" / "qf"


class WeaponCliTests(unittest.TestCase):
    def run_cli(self, *args, cwd=PROJECT):
        return subprocess.run(
            [str(CLI), "validate-weapons", *map(str, args), "--json"],
            cwd=cwd, capture_output=True, text=True, timeout=30, check=False,
        )

    def test_shipped_layers_and_winning_source(self):
        result = self.run_cli("mods/core", "mods/fortress", "examples/weapon_lab")
        self.assertEqual(result.returncode, 0, result.stderr)
        report = json.loads(result.stdout)
        self.assertTrue(report["ok"])
        self.assertEqual(report["files_checked"], 9)
        self.assertTrue(report["sources"]["rocket_launcher"].endswith(
            "mods/fortress/weapons/rocket_launcher.json"))
        self.assertGreater(report["assets"][0]["triangles"], 0)

    def test_invalid_file_from_another_working_directory(self):
        with tempfile.TemporaryDirectory() as scratch:
            weapons = Path(scratch) / "my_mod" / "weapons"
            weapons.mkdir(parents=True)
            definition = {"id": "bad", "display_name": "Bad",
                          "fire_mode": "hitscan", "fire_cooldown": 0}
            (weapons / "bad.json").write_text(json.dumps(definition))
            result = self.run_cli("my_mod", cwd=scratch)
            self.assertEqual(result.returncode, 1, result.stderr)
            report = json.loads(result.stdout)
            self.assertFalse(report["ok"])
            self.assertEqual(report["errors"][0]["field"], "fire_cooldown")
            self.assertTrue(report["errors"][0]["file"].endswith("bad.json"))

    def test_missing_model_is_a_content_error(self):
        with tempfile.TemporaryDirectory() as scratch:
            weapons = Path(scratch) / "weapons"
            weapons.mkdir()
            (weapons / "model.json").write_text(json.dumps({
                "id": "model", "display_name": "Model", "fire_mode": "hitscan",
                "fire_cooldown": 0.1, "viewmodel_glb": "missing.glb",
            }))
            result = self.run_cli(scratch)
            self.assertEqual(result.returncode, 1, result.stderr)
            self.assertEqual(json.loads(result.stdout)["errors"][0]["field"], "viewmodel_glb")

    def test_empty_or_missing_directory_fails(self):
        with tempfile.TemporaryDirectory() as scratch:
            for directory in (scratch, str(Path(scratch) / "missing")):
                result = self.run_cli(directory)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertFalse(json.loads(result.stdout)["ok"])

    def test_usage_errors(self):
        for args in ((), ("mods/core", "--unknown")):
            result = self.run_cli(*args)
            self.assertEqual(result.returncode, 2, result.stderr)


if __name__ == "__main__":
    unittest.main()
