"""Verify the agent-facing stdout contract and process exit codes."""

import json
from pathlib import Path
import shutil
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

    def test_external_mod_accepts_contained_relative_models(self):
        with tempfile.TemporaryDirectory() as scratch:
            mod = Path(scratch) / "my_mod"
            shutil.copytree(PROJECT / "examples/weapon_lab", mod)
            result = self.run_cli("my_mod", cwd=scratch)
            self.assertEqual(result.returncode, 0, result.stderr)
            report = json.loads(result.stdout)
            self.assertTrue(report["ok"])
            self.assertEqual(len(report["assets"]), 2)
            self.assertTrue(all(Path(asset["path"]).resolve().is_relative_to(mod.resolve())
                                for asset in report["assets"]))

    def test_model_paths_cannot_escape_mod_root(self):
        with tempfile.TemporaryDirectory() as scratch:
            mod = Path(scratch) / "my_mod"
            weapons = mod / "weapons"
            weapons.mkdir(parents=True)
            outside = Path(scratch) / "my_mod-neighbor"
            outside.mkdir()
            shutil.copy(PROJECT / "examples/weapon_lab/models/pulse_carbine.glb",
                        outside / "model.glb")
            (mod / "linked_models").symlink_to(outside, target_is_directory=True)
            (mod / "linked.glb").symlink_to(outside / "model.glb")
            for reference in ("../../my_mod-neighbor/model.glb",
                              "../linked_models/model.glb", "../linked.glb",
                              "res://../../outside.glb", str(outside / "model.glb")):
                with self.subTest(reference=reference):
                    (weapons / "model.json").write_text(json.dumps({
                        "id": "model", "display_name": "Model", "fire_mode": "hitscan",
                        "fire_cooldown": 0.1, "viewmodel_glb": reference,
                    }))
                    result = self.run_cli(mod)
                    self.assertEqual(result.returncode, 1, result.stderr)
                    report = json.loads(result.stdout)
                    self.assertFalse(report["ok"])
                    self.assertEqual(report["assets"], [])
                    self.assertEqual(report["errors"][0]["field"], "viewmodel_glb")
                    self.assertIn("within this mod directory", report["errors"][0]["message"])

    def test_usage_errors(self):
        for args in ((), ("mods/core", "--unknown")):
            result = self.run_cli(*args)
            self.assertEqual(result.returncode, 2, result.stderr)

    def test_effect_profile_reports_nested_field_errors(self):
        with tempfile.TemporaryDirectory() as scratch:
            weapons = Path(scratch) / "weapons"
            weapons.mkdir()
            definition = {"id": "fx", "display_name": "FX", "fire_mode": "hitscan",
                          "fire_cooldown": 0.1, "effects": {"spark_count": 33}}
            source = weapons / "fx.json"
            source.write_text(json.dumps(definition))
            result = self.run_cli(scratch)
            self.assertEqual(result.returncode, 1, result.stderr)
            self.assertEqual(json.loads(result.stdout)["errors"][0]["field"], "effects.spark_count")
            definition["effects"] = {"spark_count": 0, "smoke": False, "beam_width": 0.04}
            source.write_text(json.dumps(definition))
            result = self.run_cli(scratch)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertTrue(json.loads(result.stdout)["ok"])


if __name__ == "__main__":
    unittest.main()
