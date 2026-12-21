#!/usr/bin/env python
import os, shutil

env = SConscript("godot-cpp/SConstruct", {"api_version": "4.7"})

addon_bin = "PDFTesting/addons/rabidpdf/bin"
platform = env["platform"]
arch = env["arch"]
pdfium_os = {"windows": "win", "macos": "mac", "linux": "linux"}[platform]
pdfium_arch = {"x86_64": "x64", "arm64": "arm64", "universal": "univ"}.get(arch, arch)
pdfium_dir = os.path.join("thirdparty", "pdfium", f"{pdfium_os}-{pdfium_arch}")
if not os.path.isdir(pdfium_dir):
    raise SystemExit(f"PDFium not found at {pdfium_dir}; run: python tools/fetch_pdfium.py {pdfium_os} {pdfium_arch}")

version = open("VERSION").read().strip()
env.Append(CPPDEFINES=[("RABIDPDF_VERSION", '\\"%s\\"' % version)])
env.Append(CPPPATH=["src/", os.path.join(pdfium_dir, "include")])
sources = Glob("src/*.cpp")

if platform == "windows":
    env.Append(LIBPATH=[os.path.join(pdfium_dir, "lib")], LIBS=["pdfium.dll"])
    runtime = os.path.join(pdfium_dir, "bin", "pdfium.dll")
    post = [Copy("$TARGET", "$SOURCE")]
elif platform == "linux":
    env.Append(LIBPATH=[os.path.join(pdfium_dir, "lib")], LIBS=["pdfium"], LINKFLAGS=["-Wl,-rpath,'$$ORIGIN'"])
    runtime = os.path.join(pdfium_dir, "lib", "libpdfium.so")
    post = [Copy("$TARGET", "$SOURCE")]
else:  # macos: link against the copy in the addon bin dir, whose install name is rewritten
    runtime = os.path.join(pdfium_dir, "lib", "libpdfium.dylib")
    env.Append(LIBPATH=[addon_bin], LIBS=["pdfium"], LINKFLAGS=["-Wl,-rpath,@loader_path"])
    post = [Copy("$TARGET", "$SOURCE"), "install_name_tool -id @rpath/libpdfium.dylib $TARGET"]

library = env.SharedLibrary(f"{addon_bin}/librabidpdf{env['suffix']}{env['SHLIBSUFFIX']}", source=sources)
copy = env.Command(os.path.join(addon_bin, os.path.basename(runtime)), runtime, post)
env.Depends(library, copy)  # PDFium must be in place before linking (matters on macOS)
env.NoCache(library)
Default(library, copy)
