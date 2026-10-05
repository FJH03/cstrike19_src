"""Rebuild extra-pak/CSGO-2019-Libs-x64-add.zip from the current tree.

The x64 port needs a handful of inputs that are neither in git (src/lib is
ignored) nor in the 2026-09-01 base libs zip.  This script packs them up:

  * self-built runtime DLLs under game/bin/x64 (v8 / video stub)
  * src/lib inputs built outside the normal x64 build (pcre, jpeglib, bzip2,
    video64 import libs, pango/fontconfig import libs, AES stub, gcsdk shims,
    steam_api import libs)

game/ only carries build outputs, so the prebuilt runtime dlls
(offline_steam_x64, steam_api64, MSYS2 pango/cairo stack) are not in the tree -
they are preserved from the zip being regenerated (it is their only home);
deploy_x64.ps1 unpacks them into the install.

See tools/x64_inputs.md for per-file rebuild notes.  Run from anywhere:

    E:\\py 3.12\\python.exe tools\\make_x64_add_zip.py

It also writes x64-add-manifest.txt (md5/size/path) into the zip.
"""
import hashlib
import os
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "extra-pak", "CSGO-2019-Libs-x64-add.zip")

FILES = [
    # runtime DLLs we build ourselves (game/bin/x64)
    "game/bin/x64/v8.dll",
    "game/bin/x64/v8_libbase.dll",
    "game/bin/x64/v8_libplatform.dll",
    "game/bin/x64/video.dll",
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


# runtime files this repo builds -> keep the tree copy, never the preserved one
BUILD_OWNED = {"v8.dll", "v8_libbase.dll", "v8_libplatform.dll", "video.dll"}


def LoadPrebuiltFromExistingZip():
    """Prebuilt runtime dlls (offline_steam_x64 / steam_api64 / MSYS2 stack)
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
    files = list(FILES)
    prebuilt = LoadPrebuiltFromExistingZip()

    missing = [f for f in files if not os.path.isfile(os.path.join(ROOT, f))]
    if missing:
        raise SystemExit("missing:\n" + "\n".join(missing))

    tmp = OUT + ".tmp"
    if os.path.exists(tmp):
        os.remove(tmp)
    with zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for path in files:
            z.write(os.path.join(ROOT, path), path)
        for name, data in sorted(prebuilt.items()):
            z.writestr(name, data)
        lines = [
            "CSGO2019 x64 add-on libs (see tools/x64_inputs.md sections B/C)",
            "base: E:\\个人文件\\game\\CSGO-2019-Libs.zip (2026-09-01)",
            "game/bin/x64 prebuilt dlls are preserved inside this zip; deploy_x64.ps1 unpacks them",
            "",
        ]
        for path in files:
            full = os.path.join(ROOT, path)
            h = hashlib.md5(open(full, "rb").read()).hexdigest()
            lines.append("%s  %10d  %s" % (h, os.path.getsize(full), path))
        for name, data in sorted(prebuilt.items()):
            lines.append("%s  %10d  %s" % (hashlib.md5(data).hexdigest(), len(data), name))
        z.writestr("x64-add-manifest.txt", "\n".join(lines) + "\n")

    os.replace(tmp, OUT)
    with zipfile.ZipFile(OUT) as z:
        print("wrote %s (%d bytes, %d entries, %d prebuilt preserved)"
              % (OUT, os.path.getsize(OUT), len(z.namelist()), len(prebuilt)))


if __name__ == "__main__":
    main()
