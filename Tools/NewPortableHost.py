"""Export helper for NewPortableHost.ps1. Never tags, loads or starts an image."""
import gzip
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import shutil
import sys
import tarfile
import tempfile

TOOLS = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("portable", TOOLS / "PortableHost.py")
host = importlib.util.module_from_spec(spec)
spec.loader.exec_module(host)


def add(tar, name, content):
    item = tarfile.TarInfo(name)
    item.size = len(content)
    tar.addfile(item, io.BytesIO(content))


def normalize(source, target, pair, info):
    # Avoid replaying any tag mappings in Docker's repositories or OCI index.
    # Emit only the selected config + raw layers in docker-save v1.2 format.
    image = "modarena-server:player-" + pair["inputs"][:12]
    with tarfile.open(source, "r:") as src, tarfile.open(target, "x:") as out:
        rows = json.loads(host.small(src, "manifest.json"))
        host.require(len(rows) == 1 and rows[0]["RepoTags"] in ([image], ["docker.io/library/" + image]),
                     "Expected a single promoted release. No extra image tags may be transferred.")
        row = rows[0]
        config = host.small(src, row["Config"])
        pair["config"] = hashlib.sha256(config).hexdigest()
        host.require(Path(row["Config"]).stem == pair["config"], "Saved config path differs from digest.")
        doc = json.loads(config)
        host.validate_config(doc["config"], pair["inputs"])
        diff = doc["rootfs"]["diff_ids"]
        host.require(diff == info["RootFS"]["Layers"] and len(row["Layers"]) == len(diff),
                     "Saved image differs from inspected layers.")
        manifest = host.descriptor(pair, len(diff))
        add(out, "manifest.json", json.dumps(manifest).encode("ascii"))
        add(out, manifest[0]["Config"], config)
        for name, new_name in zip(row["Layers"], manifest[0]["Layers"]):
            member = src.getmember(name)
            host.require(member.isfile(), "Invalid Docker layer.")
            item = tarfile.TarInfo(new_name)
            with src.extractfile(member) as raw:
                header = raw.read(4)
                raw.seek(0)
                if header[:2] == b"\x1f\x8b":
                    # ISIZE is exact for these layers. Detect overflow/multiple gzip members.
                    raw.seek(-4, 2)
                    item.size = int.from_bytes(raw.read(4), "little")
                    raw.seek(0)
                    with gzip.GzipFile(fileobj=raw) as layer:
                        out.addfile(item, layer)
                        host.require(not layer.read(1), "Oversized or multipart gzip layer.")
                else:
                    host.require(header != b"\x28\xb5\x2f\xfd", "Unexpected zstd layer.")
                    item.size = member.size
                    out.addfile(item, raw)


def export(destination, inputs, version, server, client, zip_hash):
    root = Path(destination)
    host.mounted(root)
    host.require(not root.exists(), "Choose a fresh destination.")
    host.tag(inputs)
    image = "modarena-server:player-" + inputs[:12]
    distro = "ModArenaDocker"
    info = host.inspect_image(distro, image, inputs)
    pair = dict(format=1, version=version, inputs=inputs, client=zip_hash, server=server,
                sourceImage=info["Id"], network=host.NETWORK)
    root.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=root.parent) as tmp:
        work = Path(tmp)
        out = work / "release"
        out.mkdir()
        for name in ("PortableHost.py", "DockerLoopback.py"):
            shutil.copyfile(TOOLS / name, out / name)
        shutil.copyfile(TOOLS.parent / "Docs" / "PortableHost.md", out / "PortableHost.md")
        source = work / "docker.tar"
        print("Saving", image, info["Id"], flush=True)
        host.docker(distro, "image", "save", "--output", host.mounted(source), image)
        host.require(host.inspect_image(distro, image, inputs)["Id"] == info["Id"], "Selected image changed.")
        normalize(source, out / "server.tar", pair, info)
        pair["files"] = {name: host.file_hash(out / name) for name in host.FILES}
        (out / "pair.json").write_text(json.dumps(pair, sort_keys=True, indent=2) + "\n", encoding="ascii")
        checksum = host.file_hash(out / "pair.json")
        _, data = host.verify(out, checksum, Path(client))
        host.inspect_image(distro, image, inputs, data)
        out.rename(root)  # On Windows the target must not exist.
    print("Exported", root)
    print("Record separately. Trusted pair.json SHA-256:", checksum)
    print("Offline verification:")
    print(f'& "{sys.executable}" -I -B "{root / "PortableHost.py"}" verify --manifest-sha256 {checksum} --client "{client}"')


if __name__ == "__main__":
    export(*sys.argv[1:])
