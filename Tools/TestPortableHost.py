"""Synthetic transfer and mocked Docker checks. No WSL, Docker, sockets or game processes."""
from argparse import Namespace
import copy
import gzip
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import shutil
import tarfile
import tempfile
import unittest
from unittest.mock import patch

TOOLS = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("exporter", TOOLS / "NewPortableHost.py")
exporter = importlib.util.module_from_spec(spec)
spec.loader.exec_module(exporter)
host = exporter.host


def digest(data):
    return hashlib.sha256(data).hexdigest()


def layer(name, data):
    buf = io.BytesIO()
    with tarfile.open(mode="w:", fileobj=buf) as tar:
        exporter.add(tar, name, data)
    return buf.getvalue()


class Transfer(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.client = self.root / "client.zip"
        self.client.write_bytes(b"asserted client bytes")
        self.inputs = digest(b"fixture")
        self.elf = b"test binary"
        self.layers = [layer("a", b"old"), layer(host.ELF, self.elf)]
        self.image_id = "sha256:" + digest(b"image")
        self.source_image = "modarena-server:player-" + self.inputs[:12]
        runtime = {"Labels": {"io.modarena.inputs": self.inputs, "io.modarena.conversions": host.CONVERSIONS},
                   "Env": ["MODARENA_CONVERSIONS=" + host.CONVERSIONS], "WorkingDir": "/opt/shipping",
                   "Entrypoint": ["/usr/local/bin/modarena"], "User": "19001:19001", "Healthcheck": {"Test": ["CMD"]}}
        ids = ["sha256:" + digest(blob) for blob in self.layers]
        self.info = dict(Os="linux", Architecture="amd64", Id=self.image_id, Config=runtime, RootFS=dict(Layers=ids))
        self.data = dict(os="linux", architecture="amd64", config=runtime, rootfs=dict(type="layers", diff_ids=ids))
        self.source = self.root / "source.tar"
        self.write_source()
        self.docker = self.enterContext(patch.object(host, "docker", side_effect=self.mock_docker))
        self.enterContext(patch.object(host, "mounted", side_effect=str))
        self.out = self.root / "out"
        self.export()
        self.checksum = host.file_hash(self.out / "pair.json")
        self.pair = json.loads((self.out / "pair.json").read_bytes())
        self.docker.reset_mock()

    def write_source(self, tags=None):
        config = json.dumps(self.data).encode()
        path = "blobs/sha256/" + digest(config)
        row = dict(Config=path, RepoTags=tags or [self.source_image], Layers=["raw", "zipped"])
        with tarfile.open(self.source, "w:") as tar:
            exporter.add(tar, "manifest.json", json.dumps([row]).encode())
            exporter.add(tar, path, config)
            exporter.add(tar, "index.json", b"must not be copied")
            exporter.add(tar, "raw", self.layers[0])
            exporter.add(tar, "zipped", gzip.compress(self.layers[1]))

    def export(self):
        exporter.export(self.out, self.inputs, "1.0.6", digest(self.elf), self.client, host.file_hash(self.client))

    def mock_docker(self, distro, *args):
        if args[:2] == ("image", "save"):
            shutil.copyfile(self.source, args[3])
        elif args[:2] == ("image", "inspect"):
            return json.dumps([self.info])
        elif args[:2] == ("image", "ls") or args[0] == "ps":
            return ""
        elif args[:2] == ("image", "load") or args[0] in ("stop", "rm"):
            pass
        elif args[0] == "run":
            return "d" * 64
        elif args[0] == "inspect":
            return "running healthy"
        else:
            raise AssertionError(args)

    def verify(self):
        return host.verify(self.out, self.checksum, self.client)

    def test_verify_is_offline_and_non_destructive(self):
        self.assertEqual(self.verify(), (self.pair, self.data))
        with self.assertRaises(ValueError):
            self.export()
        self.docker.assert_not_called()

    def test_tampering_and_wrong_client(self):
        for name in (*host.FILES, "pair.json"):
            path = self.out / name
            raw = path.read_bytes()
            path.write_bytes(raw + b"x")
            with self.assertRaises(ValueError):
                self.verify()
            path.unlink()
            with self.assertRaises(FileNotFoundError):
                self.verify()
            path.write_bytes(raw)
        self.client.write_bytes(b"another build")
        with self.assertRaisesRegex(ValueError, "Windows ZIP"):
            self.verify()
        self.docker.assert_not_called()

    def test_reject_incompatible_releases_even_with_a_fresh_pin(self):
        path = self.out / "pair.json"
        for field, value in (("network", host.NETWORK + 1), ("format", 999),
                             ("version", ""), ("sourceImage", "unrelated")):
            path.write_text(json.dumps({**self.pair, field: value}))
            with self.assertRaisesRegex(ValueError, "release metadata"):
                host.verify(self.out, host.file_hash(path), self.client)
        self.docker.assert_not_called()

    def test_runtime_substitution(self):
        for field, value in [("User", "0"), ("Entrypoint", ["/bin/sh"]), ("WorkingDir", "/opt"),
                             ("Labels", {"io.modarena.inputs": "f" * 64}), ("Cmd", ["--check"])]:
            with self.assertRaises(ValueError):
                host.validate_config({**self.info["Config"], field: value}, self.inputs)
        for key in ("server", "config", "inputs"):
            with self.assertRaises((ValueError, KeyError)):
                host.verify_image(self.out / "server.tar", {**self.pair, key: "e" * 64})
        with tarfile.open(self.out / "server.tar", "a") as tar:
            exporter.add(tar, "repositories", b"another tag")
        with self.assertRaisesRegex(ValueError, "archive contents"):
            host.verify_image(self.out / "server.tar", self.pair)

    def test_foreign_images_and_bad_layers(self):
        for tags in (["unrelated:x"], [self.source_image, "other:tag"]):
            self.write_source(tags)
            with self.assertRaisesRegex(ValueError, "single promoted"):
                exporter.normalize(self.source, self.root / f"{len(tags)}.tar", self.pair, self.info)
        self.layers[0] = layer("a", b"untrusted")
        self.write_source()
        path = self.root / "tampered.tar"
        exporter.normalize(self.source, path, self.pair, self.info)
        with self.assertRaisesRegex(ValueError, "layer differs"):
            host.verify_image(path, self.pair)

    def test_install_separate_and_collisions(self):
        host.install(self.out, "Ubuntu", self.pair, self.data)
        self.assertEqual([c.args[2] for c in self.docker.call_args_list], ["ls", "load", "inspect"])
        self.docker.side_effect = [host.tag(self.inputs)]
        with self.assertRaisesRegex(ValueError, "already exists"):
            host.install(self.out, "Ubuntu", self.pair, self.data)

    def test_play_constraints(self):
        args = Namespace(mode="DM", arena=None, lan_address=None, guest_address=None, distro="Ubuntu")
        for mutation in (dict(mode="UNKNOWN"), dict(mode="DM", arena="Cableworks"),
                         dict(lan_address="192.168.1.2"), dict(guest_address="10.0.0.1"),
                         dict(lan_address="10.0.0.1", guest_address="123.1.2.3")):
            with self.assertRaises(ValueError):
                host.play(Namespace(**{**vars(args), **mutation}), self.pair, self.data)
        self.docker.assert_not_called()
        self.docker.side_effect = [host.ROOM]
        with self.assertRaisesRegex(ValueError, "name in use"):
            host.play(args, self.pair, self.data)
        self.docker.side_effect = self.mock_docker
        unrelated = copy.deepcopy(self.data)
        unrelated["rootfs"]["diff_ids"].reverse()
        with self.assertRaisesRegex(ValueError, "Installed layers"):
            host.play(args, self.pair, unrelated)
        with patch.object(host.importlib.util, "module_from_spec") as module:
            with patch.object(host.importlib.util, "spec_from_file_location"):
                host.play(args, self.pair, self.data)
                module.return_value.host.assert_called_once_with(7777, 7777, "Ubuntu", lan_address=None, guest_address=None)
        run, _, stop, remove = self.docker.call_args_list[-4:]
        self.assertIn("127.0.0.1:7777:7777/udp", run.args)
        self.assertIn("--pull=never", run.args)
        self.assertEqual(run.args[-1], self.image_id)
        self.assertEqual(stop.args[-1], "d" * 64)
        self.assertEqual(remove.args, ("Ubuntu", "rm", "d" * 64))

    def test_private_playlists_and_cleanup_on_unhealthy(self):
        for mode, arenas in host.MAPS.items():
            for arena in arenas:
                options = host.room_args(mode, arena, self.image_id)
                self.assertIn("ARENA=" + arena, options)
                self.assertIn("MODE=" + mode, options)
                self.assertIn("SLOTS=2", options)
                self.assertIn("NETWORK_VERSION=61469031", options)
        args = Namespace(mode="RELAY", arena="Sunlock", lan_address="192.168.1.3",
                         guest_address="192.168.1.4", distro="Ubuntu")
        self.docker.side_effect = ["", json.dumps([self.info]), "e" * 64, "running unhealthy", "", ""]
        with self.assertRaisesRegex(ValueError, "health check"):
            host.play(args, self.pair, self.data)
        self.assertEqual(self.docker.call_args_list[-1].args, ("Ubuntu", "rm", "e" * 64))


if __name__ == "__main__":
    unittest.main(buffer=True)
