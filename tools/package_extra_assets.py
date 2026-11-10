"""Build Git-sized VPK volumes from extra-pak/csgo; optionally deploy them.

python tools/package_extra_assets.py
python tools/package_extra_assets.py --prune-source --deploy E:/csgo_2019 --deploy E:/csgo-2019-win64

gameinfo.txt, items_game.txt, vmtcache.txt, Panorama localization, and cfg remain
loose. Shader ZIP volumes are handled separately.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import zlib

sys.dont_write_bytecode = True
from vpk_extract import extract, read_tree

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "extra-pak/csgo"
PREFIX = "csgo2019_extra"
INDEX = PREFIX + "_dir.vpk"
ARCHIVE_RE = re.compile(r"csgo2019_extra_(?:dir|\d{3})\.vpk\Z")
GIT_LIMIT = 100 * 1024 * 1024
LOOSE_FILES = {"gameinfo.txt", "scripts/items/items_game.txt", "resource/vmtcache.txt",
               "resource/csgo_english.txt", "resource/csgo_schinese.txt"}


def asset_name(name):
    if (not isinstance(name, str) or not name or
            any(character in name for character in ("\\", ":", "\n", "\r", '"')) or
            any(part in {"", ".", ".."} for part in name.split("/"))):
        raise RuntimeError(f"Invalid packed asset path: {name!r}")
    return name


def sha256(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def write_if_changed(source, target):
    if target.is_file() and sha256(source) == sha256(target):
        return False
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(source, target)
    if sha256(source) != sha256(target):
        raise RuntimeError(f"Copy hash mismatch: {target}")
    return True


def inputs(output, work):
    sources = {}
    previous_manifest = output / "manifest.json"
    if previous_manifest.is_file():
        previous = json.loads(previous_manifest.read_text(encoding="utf-8"))
        verify(output, previous)
        entries, _ = read_tree(output / INDEX)
        for item in previous["files"]:
            relative = Path(asset_name(item["path"]))
            if relative.parts[0] == "cfg" or relative.as_posix() in LOOSE_FILES:
                continue
            if (SOURCE / relative).is_file():
                continue
            source = work / "existing" / relative
            source.parent.mkdir(parents=True, exist_ok=True)
            source.write_bytes(extract(output / INDEX, entries[item["path"]]))
            sources[item["path"]] = source
    for path in sorted(SOURCE.rglob("*")):
        if not path.is_file():
            continue
        relative = path.relative_to(SOURCE)
        if relative.parts[0] == "cfg" or relative.as_posix() in LOOSE_FILES:
            continue
        if path.suffix.lower() in {".vpk", ".dll", ".exe", ".pdb", ".zip", ".pbin"}:
            raise RuntimeError(f"Unexpected asset type: {relative}")
        if not path.resolve().is_relative_to(SOURCE):
            raise RuntimeError(f"Source asset resolves outside extra-pak/csgo: {path}")
        sources[asset_name(relative.as_posix())] = path
    records = []
    for relative, path in sorted(sources.items()):
        data = path.read_bytes()
        if len(data) >= GIT_LIMIT:
            raise RuntimeError(f"Single asset exceeds the Git file limit: {relative}")
        records.append(dict(path=relative, size=len(data),
                            sha256=hashlib.sha256(data).hexdigest(),
                            crc32=f"{zlib.crc32(data):08x}"))
    if not records:
        raise RuntimeError("No assets found")
    return records, sources


def verify(directory, manifest):
    entries, version = read_tree(directory / INDEX)
    expected = {asset_name(item["path"]): item for item in manifest["files"]}
    if version != 2 or len(expected) != len(manifest["files"]) or set(entries) != set(expected):
        raise RuntimeError("VPK version or entry list mismatch")
    for name, item in expected.items():
        data = extract(directory / INDEX, entries[name])
        if (len(data) != item["size"] or
                hashlib.sha256(data).hexdigest() != item["sha256"] or
                f"{zlib.crc32(data):08x}" != item["crc32"]):
            raise RuntimeError(f"VPK asset mismatch: {name}")
    for item in manifest["archives"]:
        name = item["path"]
        if not ARCHIVE_RE.fullmatch(name):
            raise RuntimeError(f"Unexpected archive name: {name}")
        path = directory / name
        if path.stat().st_size != item["size"] or sha256(path) != item["sha256"]:
            raise RuntimeError(f"VPK volume hash mismatch: {path}")
        if path.stat().st_size >= GIT_LIMIT:
            raise RuntimeError(f"VPK volume exceeds the Git file limit: {path}")


def build(vpk, output, chunk_mib):
    for name in sorted(LOOSE_FILES):
        if not (SOURCE / name).is_file():
            raise RuntimeError(f"Missing required loose file: {SOURCE / name}")
    temp_root = Path(tempfile.gettempdir()) / "csgo2019_work"
    temp_root.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="vpk_assets_", dir=temp_root) as scratch:
        work = Path(scratch)
        records, sources = inputs(output, work)
        control = work / "assets.kv"
        blocks = []
        for item in records:
            source = sources[item["path"]].as_posix()
            if any(character in source for character in ('"', '\n', '\r')):
                raise RuntimeError(f"Unsupported asset path: {source}")
            blocks.append('"%s"\n{\n "srcpath" "%s"\n "destpath" "%s"\n "preloadsize" "0"\n}\n'
                          % (item["path"], source, item["path"]))
        control.write_text("".join(blocks), encoding="utf-8")
        log = work / "vpk.log"
        with log.open("w", encoding="utf-8") as stream:
            process = subprocess.run([str(vpk), "-P", "-c", str(chunk_mib), "k",
                                      str(work / (PREFIX + ".vpk")), str(control)],
                                     cwd=work, stdout=stream, stderr=subprocess.STDOUT,
                                     creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        if process.returncode:
            raise RuntimeError(log.read_text(encoding="utf-8", errors="replace")[-6000:])
        archives = sorted(path for path in work.glob(PREFIX + "_*.vpk")
                          if ARCHIVE_RE.fullmatch(path.name))
        if not (work / INDEX).is_file() or len(archives) < 2:
            raise RuntimeError("VPK did not produce an index and data volume")
        manifest = dict(format=1, chunk_mib=chunk_mib, files=records,
                        archives=[dict(path=path.name, size=path.stat().st_size,
                                       sha256=sha256(path)) for path in archives])
        verify(work, manifest)
        output.mkdir(parents=True, exist_ok=True)
        for path in archives:
            write_if_changed(path, output / path.name)
        current = {path.name for path in archives}
        # Only this package's numbered volumes are eligible for stale-file removal.
        for path in output.glob(PREFIX + "_*.vpk"):
            if ARCHIVE_RE.fullmatch(path.name) and path.name not in current:
                path.unlink()
        (output / "manifest.json").write_text(
            json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    verify(output, manifest)
    print(f"VPK v2: {len(records)} assets, {len(archives) - 1} data volumes; "
          f"largest {max(item['size'] for item in manifest['archives']) / 1024**2:.2f} MiB")
    return manifest


def prune_empty_asset_directories(root, manifest):
    root = root.resolve(strict=True)
    parents = set()
    for item in manifest["files"]:
        directory = (root / asset_name(item["path"])).parent
        while directory != root:
            if not directory.resolve().is_relative_to(root):
                raise RuntimeError(f"Asset directory resolves outside its root: {directory}")
            parents.add(directory)
            directory = directory.parent
    removed = 0
    for directory in sorted(parents, key=lambda path: len(path.parts), reverse=True):
        if directory.is_symlink() or directory.is_junction():
            continue
        if directory.is_dir() and not any(directory.iterdir()):
            directory.rmdir()
            removed += 1
    return removed


def deploy(output, manifest, target):
    target = target.resolve(strict=True)
    if target.is_relative_to(ROOT) or target.drive.lower() == "o:":
        raise RuntimeError(f"Refusing deployment target: {target}")
    game = (target / "csgo").resolve(strict=True)
    if not game.is_relative_to(target) or game.is_relative_to(ROOT):
        raise RuntimeError(f"Game directory resolves outside the installation: {game}")
    if not (game / "gameinfo.txt").is_file():
        raise RuntimeError(f"Not an existing game installation: {target}")
    relative_paths = [item["path"] for item in manifest["files"] + manifest["archives"]]
    relative_paths += sorted(LOOSE_FILES)
    relative_paths += [path.relative_to(SOURCE).as_posix()
                       for path in (SOURCE / "cfg").rglob("*") if path.is_file()]
    for relative in relative_paths:
        destination = (game / relative).resolve()
        if not destination.is_relative_to(game) or destination.is_relative_to(ROOT):
            raise RuntimeError(f"Asset path resolves outside the installation: {destination}")
    # Check inventory/config state before changing only our explicitly named files.
    protected = {}
    for directory in (target / "userdata", game / "cfg"):
        if directory.is_dir():
            for path in directory.rglob("*"):
                if path.is_file():
                    protected[path] = sha256(path)
    for item in manifest["archives"]:
        write_if_changed(output / item["path"], game / item["path"])
    verify(game, manifest)
    current = {item["path"] for item in manifest["archives"]}
    for path in game.glob(PREFIX + "_*.vpk"):
        if ARCHIVE_RE.fullmatch(path.name) and path.name not in current:
            path.unlink()
    # Mount only after every volume has been copied and verified.
    for relative in sorted(LOOSE_FILES):
        write_if_changed(SOURCE / relative, game / relative)
    for source in (SOURCE / "cfg").rglob("*"):
        if source.is_file():
            destination = game / source.relative_to(SOURCE)
            if not destination.exists():
                write_if_changed(source, destination)
    removed = 0
    preserved = []
    for item in manifest["files"]:
        loose = game / item["path"]
        if not loose.is_file():
            continue
        if sha256(loose) == item["sha256"]:
            loose.unlink()
            removed += 1
        else:
            preserved.append(item["path"])
    empty_removed = prune_empty_asset_directories(game, manifest)
    for path, digest in protected.items():
        if not path.is_file() or sha256(path) != digest:
            raise RuntimeError(f"Inventory/config changed: {path}")
    print(f"Deployed {target}: {len(manifest['files'])} packed assets verified, "
          f"removed {removed} identical loose copies and {empty_removed} empty directories; "
          "inventory/config unchanged")
    if preserved:
        print("Preserved different loose files: " + ", ".join(preserved))


def prune_source(manifest):
    removed = 0
    for item in manifest["files"]:
        path = SOURCE / item["path"]
        resolved = path.resolve()
        if not resolved.is_relative_to(SOURCE) or resolved == SOURCE:
            raise RuntimeError(f"Asset resolves outside extra-pak/csgo: {path}")
        if path.is_file():
            if sha256(path) != item["sha256"]:
                raise RuntimeError(f"Source changed after packing: {path}")
            path.unlink()
            removed += 1
    empty_removed = prune_empty_asset_directories(SOURCE, manifest)
    print(f"Removed {removed} packed source copies and {empty_removed} empty directories; "
          "future builds merge the existing VPK with new loose updates")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vpk", type=Path, default=ROOT / "game/bin/x64/vpk.exe")
    parser.add_argument("--output", type=Path, default=ROOT / "extra-pak/vpk")
    parser.add_argument("--chunk-mib", type=int, default=64, choices=range(1, 100), metavar="1..99")
    parser.add_argument("--deploy", type=Path, action="append", default=[])
    parser.add_argument("--prune-source", action="store_true",
                        help="remove verified packed loose inputs from extra-pak/csgo")
    args = parser.parse_args()
    vpk = args.vpk.resolve(strict=True)
    output = args.output.resolve()
    forbidden = [SOURCE, ROOT / "src/lib", ROOT / "src/thirdparty"]
    if output.drive.lower() == "o:" or any(output.is_relative_to(path) for path in forbidden):
        raise RuntimeError("Package output is inside a protected directory")
    manifest = build(vpk, output, args.chunk_mib)
    for target in args.deploy:
        deploy(output, manifest, target)
    if args.prune_source:
        prune_source(manifest)


if __name__ == "__main__":
    main()
