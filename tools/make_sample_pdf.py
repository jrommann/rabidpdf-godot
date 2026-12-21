#!/usr/bin/env python3
"""Regenerate PDFTesting/addons/rabidpdf/demo/sample.pdf: 2 pages of text plus a 3-entry outline."""
import pathlib

def build() -> bytes:
    objs = {}
    objs[1] = "<< /Type /Catalog /Pages 2 0 R /Outlines 8 0 R >>"
    objs[2] = "<< /Type /Pages /Kids [3 0 R 5 0 R] /Count 2 >>"
    for pg, cont, text in ((3, 4, "Hello RabidPDF page 1"), (5, 6, "Second page")):
        objs[pg] = (f"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 400 300] /Contents {cont} 0 R "
                    "/Resources << /Font << /F1 7 0 R >> >> >>")
        s = f"BT /F1 32 Tf 40 150 Td ({text}) Tj ET 1 0 0 rg 40 60 120 40 re f"
        objs[cont] = f"<< /Length {len(s)} >>\nstream\n{s}\nendstream"
    objs[7] = "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>"
    objs[8] = "<< /Type /Outlines /First 9 0 R /Last 11 0 R /Count 3 >>"
    objs[9] = "<< /Title (Chapter 1) /Parent 8 0 R /Next 11 0 R /First 10 0 R /Last 10 0 R /Count 1 /Dest [3 0 R /Fit] >>"
    objs[10] = "<< /Title (Section 1.1) /Parent 9 0 R /Dest [3 0 R /Fit] >>"
    objs[11] = "<< /Title (Chapter 2) /Parent 8 0 R /Prev 9 0 R /Dest [5 0 R /Fit] >>"
    out = b"%PDF-1.4\n"
    offsets = []
    for i in range(1, 12):
        offsets.append(len(out))
        out += f"{i} 0 obj\n{objs[i]}\nendobj\n".encode()
    xref = len(out)
    out += b"xref\n0 12\n0000000000 65535 f \n"
    for o in offsets:
        out += f"{o:010d} 00000 n \n".encode()
    out += f"trailer\n<< /Size 12 /Root 1 0 R >>\nstartxref\n{xref}\n%%EOF\n".encode()
    return out

target = pathlib.Path(__file__).resolve().parent.parent / "PDFTesting" / "addons" / "rabidpdf" / "demo" / "sample.pdf"
target.write_bytes(build())
print("wrote", target)
