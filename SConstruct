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

# Embed doc_classes/*.xml as compiled-in editor documentation (docs panel + tooltips).
# Deliberately NOT gated by target: the stable editor loads the template_release library,
# so the doc data must be compiled into every target or the docs silently disappear.
doc_data = env.GodotCPPDocData("src/gen/doc_data.gen.cpp", source=Glob("doc_classes/*.xml"))
sources.append(doc_data)

if platform == "windows":
    env.Append(LIBPATH=[os.path.join(pdfium_dir, "lib")], LIBS=["pdfium.dll"])
    runtime = os.path.join(pdfium_dir, "bin", "pdfium.dll")
    runtime_dest = os.path.join(addon_bin, "pdfium.dll")
    post = [Copy("$TARGET", "$SOURCE")]
elif platform == "linux":
    # x86_64 and arm64 both ship a libpdfium.so, so each gets its own folder to avoid clobbering.
    # In an exported game Godot places it next to the executable, hence both rpath entries.
    arch_dir = f"linux-{arch}"
    env.Append(
        LIBPATH=[os.path.join(pdfium_dir, "lib")],
        LIBS=["pdfium"],
        LINKFLAGS=[f"-Wl,-rpath,'$$ORIGIN:$$ORIGIN/{arch_dir}'"],
    )
    runtime = os.path.join(pdfium_dir, "lib", "libpdfium.so")
    runtime_dest = os.path.join(addon_bin, arch_dir, "libpdfium.so")
    post = [Copy("$TARGET", "$SOURCE")]
else:  # macos: link against the copy in the addon bin dir, whose install name is rewritten
    runtime = os.path.join(pdfium_dir, "lib", "libpdfium.dylib")
    runtime_dest = os.path.join(addon_bin, "libpdfium.dylib")
    env.Append(LIBPATH=[addon_bin], LIBS=["pdfium"], LINKFLAGS=["-Wl,-rpath,@loader_path"])
    post = [Copy("$TARGET", "$SOURCE"), "install_name_tool -id @rpath/libpdfium.dylib $TARGET"]

library = env.SharedLibrary(f"{addon_bin}/librabidpdf{env['suffix']}{env['SHLIBSUFFIX']}", source=sources)
copy = env.Command(runtime_dest, runtime, post)
env.Depends(library, copy)  # PDFium must be in place before linking (matters on macOS)
env.NoCache(library)
Default(library, copy)
