"""Offline verification, explicit install, and foreground private hosting. Python 3.11+."""
import argparse
import ctypes
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tarfile
import time

ROOT = Path(__file__).resolve().parent
NETWORK = 61469031
CONVERSIONS = "SALTRUN,RELAY,SURGE,CIRCUIT"
FILES = ("PortableHost.py", "DockerLoopback.py", "PortableHost.md", "server.tar")
HEX = r"[0-9a-f]{64}"
ELF = "opt/shipping/ModArena/Binaries/Linux/ModArenaServer"
ROOM = "modarena-portable-7777"
BASE = ("PumpHouse", "Foundry", "Spillway")
FORTS = ("2Fort", "Well")
MAPS = {mode: BASE for mode in ("DM", "TDM", "FREEZE", "INSTAGIB", "INSTAFREEZE", "CIRCUIT")}
MAPS.update(CTF=BASE + FORTS, RELAY=FORTS, SALTRUN=("Saltworks",), SURGE=("Conduit",))


def require(condition, message):
    if not condition:
        raise ValueError(message)


def file_hash(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def mounted(path):
    path = path.resolve()
    require(os.name == "nt" and re.fullmatch(r"[A-Za-z]:", path.drive)
            and ctypes.windll.kernel32.GetDriveTypeW(path.anchor) in (2, 3),
            "Use a local Windows drive mounted under /mnt in WSL.")
    return "/mnt/" + path.drive[0].lower() + path.as_posix()[2:]


def docker(distro, *args):
    require(re.fullmatch(r"[a-zA-Z0-9][a-zA-Z0-9._-]{0,63}", distro), "Invalid WSL distribution.")
    wsl = Path(os.environ["SystemRoot"]) / "System32" / "wsl.exe"
    cmd = [wsl, "-d", distro, "-u", "root", "--cd", "/", "--exec",
           "docker", "--host", "unix:///var/run/docker.sock", *args]
    return subprocess.run(cmd, stdout=subprocess.PIPE, text=True, encoding="utf-8",
                          errors="replace", check=True).stdout.strip()


def tag(inputs):
    require(re.fullmatch(HEX, inputs), "Invalid release digest.")
    return "modarena-offline:player-" + inputs[:12]


def validate_config(runtime, inputs):
    labels = runtime["Labels"]
    require(runtime["User"] == "19001:19001" and runtime["WorkingDir"] == "/opt/shipping"
            and runtime["Entrypoint"] == ["/usr/local/bin/modarena"] and not runtime.get("Cmd")
            and labels["io.modarena.inputs"] == inputs
            and labels["io.modarena.conversions"] == CONVERSIONS
            and "MODARENA_CONVERSIONS=" + CONVERSIONS in runtime["Env"]
            and runtime.get("Healthcheck", {}).get("Test"),
            "Unexpected server settings or release label.")


def inspect_image(distro, image, inputs, expected=None):
    info, = json.loads(docker(distro, "image", "inspect", image))
    require(re.fullmatch("sha256:" + HEX, info["Id"]) and info["Os"] == "linux"
            and info["Architecture"] == "amd64", "Expected Linux amd64 image.")
    validate_config(info["Config"], inputs)
    if expected:
        # Docker's stored Id can refer to the multi-platform index, manifest or
        # config. Compare the content and execution settings, then run by Id.
        require(info["RootFS"]["Layers"] == expected["rootfs"]["diff_ids"], "Installed layers differ.")
        for field in ("User", "WorkingDir", "Entrypoint", "Cmd", "Env", "Labels", "Healthcheck",
                      "Volumes", "StopSignal", "ExposedPorts", "Shell", "OnBuild"):
            require(info["Config"].get(field) == expected["config"].get(field),
                    "Installed image differs at " + field)
    return info


def small(archive, name):
    item = archive.getmember(name)
    require(item.isfile() and item.size <= 2**20, "Invalid archive metadata.")
    return archive.extractfile(item).read()


def descriptor(pair, count):
    return [{"Config": pair["config"] + ".json", "RepoTags": [tag(pair["inputs"])],
             "Layers": [f"{i}/layer.tar" for i in range(count)]}]


def verify_image(path, pair):
    # Accept exactly one normalized docker-save manifest. Reject extra OCI
    # indexes, hidden repository mappings, links and duplicate members.
    with tarfile.open(path, "r:") as tar:
        manifest = json.loads(small(tar, "manifest.json"))
        config = small(tar, pair["config"] + ".json")
        require(hashlib.sha256(config).hexdigest() == pair["config"], "Image config hash differs.")
        data = json.loads(config)
        layers = data["rootfs"]["diff_ids"]
        require(data["os"] == "linux" and data["architecture"] == "amd64"
                and data["rootfs"]["type"] == "layers" and layers
                and manifest == descriptor(pair, len(layers)), "Unexpected image, tag or platform.")
        validate_config(data["config"], pair["inputs"])
        row = manifest[0]
        expected = ["manifest.json", row["Config"], *row["Layers"]]
        require(sorted(tar.getnames()) == sorted(expected) and all(item.isfile() for item in tar),
                "Unexpected archive contents.")
        binary = None
        for name, diff in zip(row["Layers"], layers):
            with tar.extractfile(name) as raw:
                require("sha256:" + hashlib.file_digest(raw, "sha256").hexdigest() == diff,
                        "Image layer differs at " + name)
                raw.seek(0)
                # Read tar offsets only. Never extract image files to the host.
                with tarfile.open(fileobj=raw, mode="r:") as layer:
                    for member in layer:
                        path_in_layer = member.name.removeprefix("./").lstrip("/")
                        if path_in_layer == ELF:
                            require(member.isfile(), "Unexpected server link.")
                            binary = hashlib.file_digest(layer.extractfile(member), "sha256").hexdigest()
        require(binary == pair["server"], "Server executable differs from Linux stage.")
    return data


def verify(root, checksum, client):
    require(re.fullmatch(HEX, checksum.lower()) and file_hash(root / "pair.json") == checksum.lower(),
            "Incorrect trusted SHA-256 or changed pair.json.")
    pair = json.loads((root / "pair.json").read_bytes())
    require(pair["format"] == 1 and pair["network"] == NETWORK
            and re.fullmatch(r"\d+\.\d+\.\d+", pair["version"])
            and re.fullmatch("sha256:" + HEX, pair["sourceImage"])
            and all(re.fullmatch(HEX, pair[k]) for k in ("inputs", "config", "client", "server"))
            and set(pair["files"]) == set(FILES), "Invalid release metadata.")
    require(file_hash(client) == pair["client"], "This is not the matching Windows ZIP.")
    for name in FILES:
        require(file_hash(root / name) == pair["files"][name], "Changed " + name)
    data = verify_image(root / "server.tar", pair)
    print(f"Verified {pair['version']} UE {NETWORK} {tag(pair['inputs'])}, "
          f"{len(data['rootfs']['diff_ids'])} layers, inputs {pair['inputs']}.", flush=True)
    return pair, data


def install(root, distro, pair, data):
    image = tag(pair["inputs"])
    existing = docker(distro, "image", "ls", "--all", "--format", "{{.Repository}}:{{.Tag}}")
    require(image not in existing.splitlines(), "Tag already exists. No replacement. Use play for an installed pair.")
    docker(distro, "image", "load", "--input", mounted(root / "server.tar"))
    info = inspect_image(distro, image, pair["inputs"], data)
    print("Installed", image, info["Id"], "No room started.")


def room_args(mode, arena, image_id):
    require(mode in MAPS, "Invalid playlist.")
    arena = arena or MAPS[mode][0]
    if arena in ("Sunlock", "Cableworks"):  # retired, runs 2Fort
        arena = "2Fort"
    require(arena in MAPS[mode], "Invalid arena for " + mode)
    return ["run", "-d", "--name", ROOM, "--pull=never", "--cap-drop=ALL", "--init",
            "--security-opt", "no-new-privileges:true", "--stop-timeout", "20",
            "--log-opt", "max-size=12m", "--log-opt", "max-file=3",
            "-p", "127.0.0.1:7777:7777/udp", "-e", "SCENARIO=Game", "-e", "SLOTS=2",
            "-e", f"MODE={mode}", "-e", f"ARENA={arena}", "-e", f"NETWORK_VERSION={NETWORK}", image_id]


def play(args, pair, data):
    spec = importlib.util.spec_from_file_location("bridge", ROOT / "DockerLoopback.py")
    bridge = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(bridge)
    bridge.routes(args.lan_address, args.guest_address)
    options = room_args(args.mode, args.arena, "")
    distro = args.distro
    image = tag(pair["inputs"])
    require(ROOM not in docker(distro, "ps", "-a", "--format", "{{.Names}}").splitlines(),
            "Room name in use. Inspect the existing container before trying again.")
    options[-1] = inspect_image(distro, image, pair["inputs"], data)["Id"]
    container = docker(distro, *options)
    require(re.fullmatch(HEX, container), "Unexpected container ID. Check Docker before retrying.")
    print("Started", container, flush=True)
    try:
        deadline = time.monotonic() + 150
        while time.monotonic() < deadline:
            state = docker(distro, "inspect", "--format", "{{.State.Status}} {{.State.Health.Status}}", container)
            if state == "running healthy":
                bridge.host(7777, 7777, distro, lan_address=args.lan_address, guest_address=args.guest_address)
                return
            require(state == "running starting", "Room failed health check: " + state)
            time.sleep(1)
        raise RuntimeError("Server readiness timed out.")
    finally:
        docker(distro, "stop", "-t", "20", container)
        docker(distro, "rm", container)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    actions = parser.add_subparsers(dest="step", required=True)
    for step in ("verify", "install", "play"):
        action = actions.add_parser(step, allow_abbrev=False)
        action.add_argument("--manifest-sha256", required=True)
        action.add_argument("--client", required=True, type=Path, help="Original ModArena-Windows.zip")
        if step != "verify":
            action.add_argument("--distro", default="Ubuntu")
        if step == "play":
            action.add_argument("--mode", choices=MAPS, default="DM")
            action.add_argument("--arena")
            action.add_argument("--lan-address")
            action.add_argument("--guest-address")
    args = parser.parse_args()
    pair, data = verify(ROOT, args.manifest_sha256, args.client)
    if args.step == "install":
        install(ROOT, args.distro, pair, data)
    if args.step == "play":
        mounted(ROOT)
        play(args, pair, data)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, RuntimeError, KeyError, TypeError, tarfile.TarError, subprocess.CalledProcessError) as exc:
        sys.exit(f"Host refused: {exc}")
