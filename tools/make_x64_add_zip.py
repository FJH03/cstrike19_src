"""Rebuild extra-pak/CSGO-2019-Libs-x64-add.zip from the current tree.

The x64 port needs a handful of inputs that are neither in git (src/lib is
ignored) nor in the 2026-09-01 base libs zip.  This script packs them up:

  * self-built runtime DLLs under game/bin/x64 (v8 / video stub)
  * src/lib inputs built outside the normal x64 build (pcre, jpeglib, bzip2,
    video64 import libs, pango/fontconfig import libs, AES stub, gcsdk shims,
    steam_api import libs)

game/ only carries build outputs, so the prebuilt runtime dlls
(offline_steam_x64, offline_inventory_x64, steam_api64, MSYS2 pango/cairo stack) are not in the tree -
they are preserved from the zip being regenerated (it is their only home);
deploy_x64.ps1 unpacks them into the install.

See tools/x64_inputs.md for per-file rebuild notes.  Run from anywhere:

    python tools\\make_x64_add_zip.py      (Python 3; see tools/PATHS.md)
    python tools\\make_x64_add_zip.py --offline-runtime-dir <local DLL directory>

It also writes x64-add-manifest.txt (md5/size/path) into the zip.
"""
import argparse
import hashlib
import os
import tempfile
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "extra-pak", "CSGO-2019-Libs-x64-add.zip")

FILES = [
    # runtime DLLs we build ourselves (game/bin/x64)
    "game/bin/x64/v8.dll",
    "game/bin/x64/v8_libbase.dll",
    "game/bin/x64/v8_libplatform.dll",
    # self-built src/lib inputs
    "src/lib/common/win64/pcre.lib",
    "src/lib/common/win64/pcrecpp.lib",
    "src/lib/common/win64/video64.lib",
    "src/lib/common/win64/fontconfig.lib",
    "src/lib/common/win64/glib-2.0.lib",
    "src/lib/common/win64/gobject-2.0.lib",
    "src/lib/common/win64/libfreetype-6.lib",
    "src/lib/common/win64/pango-1.0.lib",
    "src/lib/common/win64/pangoft2-1.0.lib",
    "src/lib/common/win64/2015/v8.dll.lib",
    "src/lib/common/win64/2015/v8_libbase.dll.lib",
    "src/lib/common/win64/2015/v8_libplatform.dll.lib",
    "src/lib/common/x64/bzip2.lib",
    "src/lib/common/x64/jpeglib.lib",
    "src/lib/common/x64/video64.lib",
    "src/lib/common/x64/win64/pcrecpp.lib",
    "src/lib/common/x64/win64/2015/pcre.lib",
    "src/lib/win64/release/libeay32.lib",
    "src/lib/public/x64/gcsdk_shims.lib",
    "src/lib/public/x64/steam_api.lib",
    "src/lib/public/x64/steam_api64.lib",
]


# runtime files we build ourselves -> packed from the tree (v8) or deployed
# from the tree and never carried in the zip (video.dll / vaudio_miles.dll,
# they rebuild in seconds from tools\build_*_x64.cmd)
BUILD_OWNED = {"v8.dll", "v8_libbase.dll", "v8_libplatform.dll",
               "video.dll", "vaudio_miles.dll"}

# game/bin/x64 DLLs whose only home is this zip (deploy_x64.ps1 unpacks them,
# nothing is taken from game\bin\x64): the FFmpeg 8.1 x64 runtime needed by
# video.dll / vaudio_miles.dll
ZIP_OWNED = [
    "avcodec-62.dll",
    "avformat-62.dll",
    "avutil-60.dll",
    "swscale-9.dll",
    "swresample-6.dll",
]
FFMPEG_DLL_DIR_ENV = "X64_FFMPEG_DLL_DIR"
OFFLINE_DLLS = ("offline_steam_x64.dll", "offline_inventory_x64.dll")


def LoadPrebuiltFromExistingZip():
    """Prebuilt runtime dlls (offline Steam/inventory / steam_api64 / MSYS2 stack)
    live only inside this zip now - carry them over when regenerating."""
    keep = {}
    if not os.path.exists(OUT):
        return keep
    with zipfile.ZipFile(OUT) as z:
        for name in z.namelist():
            if not name.startswith("game/bin/x64/") or name.endswith("/"):
                continue
            base = name.rsplit("/", 1)[-1]
            if base not in BUILD_OWNED:
                keep[name] = z.read(name)
    return keep


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--offline-runtime-dir", help="Import/update both closed offline DLLs from a local directory")
    args = parser.parse_args()
    files = list(FILES)
    prebuilt = LoadPrebuiltFromExistingZip()

    for name in OFFLINE_DLLS:
        key = "game/bin/x64/" + name
        if args.offline_runtime_dir:
            src = os.path.join(args.offline_runtime_dir, name)
            with open(src, "rb") as f:
                prebuilt[key] = f.read()
            print("packed %s from %s" % (key, src))
        elif key not in prebuilt:
            raise SystemExit("missing %s: use --offline-runtime-dir to import both offline DLLs" % key)

    ffmpeg_dir = os.environ.get(FFMPEG_DLL_DIR_ENV, "")
    for name in ZIP_OWNED:
        key = "game/bin/x64/" + name
        src = None
        if ffmpeg_dir:
            p = os.path.join(ffmpeg_dir, name)
            if os.path.isfile(p):
                src = p
        if src:
            with open(src, "rb") as f:
                prebuilt[key] = f.read()
            print("packed %s from %s" % (key, src))
        elif key not in prebuilt:
            raise SystemExit(
                "missing %s: set %s to the FFmpeg bin dir (first packing only)"
                % (key, FFMPEG_DLL_DIR_ENV))

    missing = [f for f in files if not os.path.isfile(os.path.join(ROOT, f))]
    if missing:
        raise SystemExit("missing:\n" + "\n".join(missing))

    work = os.path.join(tempfile.gettempdir(), "csgo2019_work")
    os.makedirs(work, exist_ok=True)
    fd, tmp = tempfile.mkstemp(prefix="x64-add-", suffix=".zip", dir=work)
    os.close(fd)
    with zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for path in files:
            z.write(os.path.join(ROOT, path), path)
        for name, data in sorted(prebuilt.items()):
            z.writestr(name, data)
        lines = [
            "CSGO2019 x64 add-on libs (see tools/x64_inputs.md sections B/C)",
            "base: CSGO-2019-Libs.zip (2026-09-01, see tools/PATHS.md)",
            "game/bin/x64 prebuilt dlls are preserved inside this zip; deploy_x64.ps1 unpacks them",
            "  (includes offline Steam/inventory and FFmpeg; video.dll / vaudio_miles.dll come from the tree)",
            "",
        ]
        for path in files:
            full = os.path.join(ROOT, path)
            h = hashlib.md5(open(full, "rb").read()).hexdigest()
            lines.append("%s  %10d  %s" % (h, os.path.getsize(full), path))
        for name, data in sorted(prebuilt.items()):
            lines.append("%s  %10d  %s" % (hashlib.md5(data).hexdigest(), len(data), name))
        z.writestr("x64-add-manifest.txt", "\n".join(lines) + "\n")

    # TEMP and the repository can be on different volumes. Protect the current
    # package in TEMP while publishing the completed archive, then remove it.
    with zipfile.ZipFile(tmp) as z:
        if z.testzip() is not None:
            raise SystemExit("generated archive failed CRC verification")
    import shutil
    backup = None
    if os.path.exists(OUT):
        fd, backup = tempfile.mkstemp(prefix="x64-add-previous-", suffix=".zip", dir=work)
        os.close(fd)
        shutil.copyfile(OUT, backup)
    try:
        shutil.copyfile(tmp, OUT)
        with open(tmp, "rb") as source, open(OUT, "rb") as target:
            if hashlib.sha256(source.read()).digest() != hashlib.sha256(target.read()).digest():
                raise OSError("published archive hash mismatch")
    except BaseException:
        if backup:
            shutil.copyfile(backup, OUT)
        raise
    if backup:
        os.remove(backup)
    os.remove(tmp)
    with zipfile.ZipFile(OUT) as z:
        print("wrote %s (%d bytes, %d entries, %d prebuilt preserved)"
              % (OUT, os.path.getsize(OUT), len(z.namelist()), len(prebuilt)))


if __name__ == "__main__":
    main()
