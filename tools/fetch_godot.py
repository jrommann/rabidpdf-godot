#!/usr/bin/env python3
"""Download a Godot editor build for CI and print the path of the executable."""
import io, os, platform, sys, urllib.request, zipfile, pathlib

VERSION = sys.argv[1] if len(sys.argv) > 1 else "4.7.2-stable"
dest = pathlib.Path(sys.argv[2] if len(sys.argv) > 2 else "godot-bin").resolve()

system = platform.system()
machine = platform.machine().lower()
if system == "Windows":
    zip_name = f"Godot_v{VERSION}_win64.exe.zip"
    exe = f"Godot_v{VERSION}_win64_console.exe"
elif system == "Darwin":
    zip_name, exe = f"Godot_v{VERSION}_macos.universal.zip", "Godot.app/Contents/MacOS/Godot"
else:
    arch = "arm64" if machine in ("aarch64", "arm64") else "x86_64"
    zip_name = f"Godot_v{VERSION}_linux.{arch}.zip"
    exe = f"Godot_v{VERSION}_linux.{arch}"

url = f"https://github.com/godotengine/godot-builds/releases/download/{VERSION}/{zip_name}"
print("Fetching", url, file=sys.stderr)
data = urllib.request.urlopen(url).read()
dest.mkdir(parents=True, exist_ok=True)
with zipfile.ZipFile(io.BytesIO(data)) as z:
    z.extractall(dest)
path = dest / exe
if system != "Windows":
    os.chmod(path, 0o755)
print(path.as_posix())
