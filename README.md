# RabidPDF

Native PDF rendering for Godot 4.7 as a GDExtension, built on [PDFium](https://github.com/bblanchon/pdfium-binaries) (prebuilt shared libs) and godot-cpp 10.0.1.

## Build (Windows x64)
```
pip install scons
git submodule update --init
python tools/fetch_pdfium.py win x64
scons platform=windows target=template_debug arch=x86_64 -j8
scons platform=windows target=template_release arch=x86_64 -j8
```
Output goes to `PDFTesting/addons/rabidpdf/bin/` (extension DLL + `pdfium.dll`).
Linux/macOS: see the CI matrix in `.github/workflows/build.yml` (linux x86_64/arm64, macOS universal). Those paths are written but not yet verified on real runners.

## API: `PDFDocument` (RefCounted)
`open(path, password="")`, `open_from_buffer(data, password="")`, `close()`, `is_open()`, `get_page_count()`, `get_page_size(i)`, `render_page(i, scale=1.0, background=Color.WHITE) -> Image`, `get_last_error()`.
See `PDFTesting/demo/demo.tscn`.


## License
MIT, see `LICENSE`. PDFium (BSD-3-Clause / Apache-2.0, fetched at build time, not stored in this repo) and godot-cpp (MIT) keep their own licenses; PDFium's license files ship inside its download under `licenses/`.
