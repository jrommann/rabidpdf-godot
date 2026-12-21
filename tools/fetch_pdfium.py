#!/usr/bin/env python3
"""Download a pdfium-binaries archive into thirdparty/pdfium/<os>-<arch>/."""
import io, sys, tarfile, urllib.request, pathlib, platform

def main():
    os_ = sys.argv[1] if len(sys.argv) > 1 else {"Windows": "win", "Darwin": "mac", "Linux": "linux"}[platform.system()]
    arch = sys.argv[2] if len(sys.argv) > 2 else "x64"
    tag = sys.argv[3] if len(sys.argv) > 3 else "latest"
    base = "https://github.com/bblanchon/pdfium-binaries/releases/"
    url = base + (f"latest/download" if tag == "latest" else f"download/{tag}") + f"/pdfium-{os_}-{arch}.tgz"
    dest = pathlib.Path(__file__).resolve().parent.parent / "thirdparty" / "pdfium" / f"{os_}-{arch}"
    print("Fetching", url)
    data = urllib.request.urlopen(url).read()
    dest.mkdir(parents=True, exist_ok=True)
    with tarfile.open(fileobj=io.BytesIO(data)) as t:
        t.extractall(dest, filter="data")
    print("Extracted to", dest)

main()
