# RabidPDF

> **Disclaimer:** This project was written with AI assistance and verified by a human.

Native PDF rendering, text search and table of contents for **Godot 4.7+**, as a GDExtension. Built on [PDFium](https://github.com/bblanchon/pdfium-binaries) (prebuilt shared libraries) and godot-cpp 10.0.1.

| Platform | Architectures | Status |
|---|---|---|
| Windows | x86_64 | Built and tested locally and in CI |
| Linux | x86_64, arm64 | Built and unit-tested in CI; not tried by hand |
| macOS | universal (x86_64 + arm64) | Built and unit-tested in CI; not tried by hand, binaries are unsigned |

## Add RabidPDF to a new Godot project

**1. Get the addon files.** Either:
- download `RabidPDF-vX.Y.Z.zip` from the [Releases page](https://github.com/jrommann/rabidpdf-godot/releases) (all platforms; unzip it into your project folder so that `addons/rabidpdf/` lands inside it), or
- download the `rabidpdf-addon` artifact of a recent CI run on the [Actions page](https://github.com/jrommann/rabidpdf-godot/actions) (same contents; needs a GitHub login), or
- build it yourself, see [Building](#building-from-source) below. This produces `PDFTesting/addons/rabidpdf/bin/`.

**2. Copy the folder into your project.** You need `rabidpdf.gdextension` and the `bin/` folder next to it:

```
your_project/
  addons/
    rabidpdf/
      rabidpdf.gdextension
      plugin.cfg, plugin.gd
      LICENSE
      demo/               (optional: viewer scene and a tabbed demo, safe to delete)
      bin/
        librabidpdf.windows.template_debug.x86_64.dll
        librabidpdf.windows.template_release.x86_64.dll
        pdfium.dll
        ... (Linux .so / macOS .dylib files for the platforms you built)
```

The `.gdextension` file always has to sit in `res://addons/rabidpdf/` unless you edit the library paths inside it. Each platform's PDFium library (`pdfium.dll`, `libpdfium.so`, `libpdfium.dylib`) must stay in the same folder as the extension library.

**3. Reload the project.** Close and reopen the project (or restart the editor). The extension loads automatically. Enabling the *RabidPDF* entry under Project Settings > Plugins is optional; it only makes the addon and its version visible there. Check the Output panel for errors, and confirm it loaded:

```gdscript
print(ClassDB.class_exists("PDFDocument"))  # true
```

**4. Use it.**

```gdscript
extends Control

var doc := PDFDocument.new()

func _ready() -> void:
    if doc.open("res://docs/manual.pdf") != OK:   # also user:// or an absolute path
        push_error(doc.get_last_error())
        return
    $TextureRect.texture = ImageTexture.create_from_image(doc.render_page(0, 2.0))
```

A complete example ships inside the addon, in `addons/rabidpdf/demo/`: `pdf_view.tscn` is a reusable viewer (page view, page spinner, search, table of contents tree, file browser), and `demo.tscn` shows five of them in tabs, each with its own document. Open `demo.tscn` and press **Run Current Scene** (F6) to try it, or instance `pdf_view.tscn` in your own UI. The `demo/` folder is optional and can be deleted.

### Notes for your own project
- Requires Godot **4.7 or newer** (`compatibility_minimum = "4.7"`).
- Only the Windows x86_64 builds are in the `.gdextension` for Windows. Other Windows architectures (x86, arm64) are not built.
- Do not commit the built binaries unless you want to. They are ignored in this repo and produced by CI.

### Exporting your game
1. Install Godot's export templates for your engine version (Editor > Manage Export Templates).
2. Build or download the **release** libraries (`template_release`); a release export uses those, a debug export uses the `template_debug` ones.
3. Export as usual. The `[dependencies]` section of `rabidpdf.gdextension` makes Godot copy `pdfium.dll` / `libpdfium.so` / `libpdfium.dylib` next to your executable. Keep them together when you ship.
4. To bundle PDFs inside the game, add `*.pdf` to the export preset's *Resources > Filters to export non-resource files*. PDFs you load from an absolute path or `user://` need no filter.
5. A working preset is in `PDFTesting/export_presets.cfg`. Example command:
   `godot --headless --path PDFTesting --export-release "Windows Desktop" ../bin/windows/PDFDemo.exe`

## API: `PDFDocument` (extends `RefCounted`)

| Method | Description |
|---|---|
| `open(path, password = "") -> Error` | Open a file. Closes any document already open. |
| `open_from_buffer(data, password = "") -> Error` | Open a PDF held in a `PackedByteArray`. |
| `close()` / `is_open() -> bool` | Release the document / check state. Closing twice is safe. |
| `get_page_count() -> int` | Number of pages, 0 when closed. |
| `get_page_size(index) -> Vector2` | Page size in points (1/72 inch); `Vector2.ZERO` for a bad index. |
| `render_page(index, scale = 1.0, background = Color.WHITE) -> Image` | Render to an `RGBA8` image of `ceil(size * scale)` pixels. Returns `null` and sets `get_last_error()` for a bad index, `scale <= 0` or a result over 16384 px. Use `Color(0, 0, 0, 0)` for a transparent background. |
| `get_page_text(index) -> String` | Extracted text of one page; empty for a bad index or an image-only page. |
| `search(query, case_sensitive = false, whole_word = false) -> Array` | One dictionary per matching page, in page order: `{page, count, snippet}` (`page` is 0-based, `snippet` is context around the first match). Empty query returns `[]`. |
| `get_outline() -> Array` | Table of contents as nested `{title, page, children}` dictionaries. `page` is 0-based, or `-1` when the entry has no target inside the document. Empty when the PDF has no outline. |
| `get_last_error() -> String` | Message from the last failed call. |
| `PDFDocument.get_version() -> String` | Static. The addon version, e.g. `"1.0.0"`. |

`open` returns `ERR_FILE_CANT_OPEN` (file missing), `ERR_FILE_CORRUPT` (not a valid PDF), `ERR_INVALID_PARAMETER` (password needed or wrong) or `ERR_INVALID_DATA` (empty buffer).

Things to know:
- Calls are synchronous, so rendering or searching a large PDF blocks the calling thread. Searching a 325-page book takes roughly 0.6 s; rendering a page takes milliseconds.
- PDFium is not thread-safe. `PDFDocument` serialises all PDFium calls with one lock, so using several documents from several threads is safe but not parallel.
- Text search only finds text that is actually stored in the PDF. Scanned pages without a text layer return nothing.

## Building from source

Requirements: Python 3, [SCons](https://scons.org/) (`pip install scons`), git, and a C++ toolchain (MSVC on Windows, GCC/Clang on Linux, Xcode tools on macOS).

```
git clone --recurse-submodules https://github.com/jrommann/rabidpdf-godot.git
cd rabidpdf-godot
pip install scons
python tools/fetch_pdfium.py win x64          # linux x64 | linux arm64 | mac univ
scons platform=windows target=template_debug   arch=x86_64 -j8
scons platform=windows target=template_release arch=x86_64 -j8
```

Use `platform=linux arch=x86_64|arm64` or `platform=macos arch=universal` on those systems. The output, including the matching PDFium library, goes to `PDFTesting/addons/rabidpdf/bin/`. The GitHub Actions workflow (`.github/workflows/build.yml`) does exactly this on all four targets, runs the tests and uploads the result.

`tools/fetch_pdfium.py <os> <arch> [tag]` downloads from [pdfium-binaries](https://github.com/bblanchon/pdfium-binaries); CI pins `chromium/8218`. Close the Godot editor before rebuilding a debug library on Windows, since it keeps the DLL loaded.

## Versioning and releases

The version lives in the `VERSION` file (semantic versioning) and is compiled into the extension; `plugin.cfg` carries the same number, and a unit test fails if they drift apart. To release:

1. Change `VERSION` and the `version` line in `PDFTesting/addons/rabidpdf/plugin.cfg`, commit.
2. `git tag v1.0.1 && git push origin v1.0.1`
3. CI builds all platforms, runs the tests, checks the tag equals `v` + `VERSION`, and publishes a GitHub Release with `RabidPDF-v1.0.1.zip`.

## Tests

Unit tests use [gdUnit4](https://github.com/godot-gdunit-labs/gdUnit4) and live in `PDFTesting/tests/`. From `PDFTesting/`:

```
godot --headless --path . -s -d --remote-debug tcp://127.0.0.1:0 \
  res://addons/gdUnit4/bin/GdUnitCmdTool.gd -a res://tests --continue --ignoreHeadlessMode
```

(On Windows, `addons\gdUnit4\runtest.cmd -a res://tests --continue` with `GODOT_BIN` set also works.) The test PDF `PDFTesting/addons/rabidpdf/demo/sample.pdf` is generated by `tools/make_sample_pdf.py`.

## Repository layout

| Path | Contents |
|---|---|
| `src/` | C++ extension source (`pdf_document.*`, `register_types.*`) |
| `SConstruct`, `godot-cpp/` | Build script and the godot-cpp submodule |
| `tools/` | PDFium and Godot download scripts, sample PDF generator |
| `PDFTesting/` | Godot test project: addon output, demo scene, tests, export preset |
| `.github/workflows/build.yml` | CI build and test matrix |

## Changelog

### 1.1.0 — 2026-12-24
- Added built-in editor documentation: every `PDFDocument` method now ships with a description, parameter docs and return-value info in `doc_classes/`, compiled into the extension library. Descriptions appear in the editor's documentation panel and as script-editor tooltips.

## License
MIT, see `LICENSE`. PDFium (BSD-3-Clause / Apache-2.0, fetched at build time, not stored in this repo) and godot-cpp (MIT) keep their own licenses; PDFium's license files ship inside its download under `licenses/`.
