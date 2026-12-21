#include "pdf_document.h"

#include <fpdf_doc.h>
#include <fpdf_text.h>
#include <fpdfview.h>

#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <mutex>
#include <vector>

using namespace godot;

// PDFium is not thread-safe: serialise every call into it.
static std::mutex &pdfium_mutex() {
	static std::mutex m;
	return m;
}

static const int MAX_RENDER_DIM = 16384;

static Error map_pdfium_error(unsigned long p_err, String &r_msg) {
	switch (p_err) {
		case FPDF_ERR_FILE: r_msg = "File not found or could not be opened"; return ERR_FILE_CANT_OPEN;
		case FPDF_ERR_FORMAT: r_msg = "File is not a valid PDF or is corrupted"; return ERR_FILE_CORRUPT;
		case FPDF_ERR_PASSWORD: r_msg = "Password required or incorrect"; return ERR_INVALID_PARAMETER;
		case FPDF_ERR_SECURITY: r_msg = "Unsupported security scheme"; return ERR_UNAUTHORIZED;
		case FPDF_ERR_PAGE: r_msg = "Page not found or content error"; return ERR_FILE_CORRUPT;
		default: r_msg = "Unknown PDFium error " + String::num_int64(p_err); return FAILED;
	}
}

#ifndef RABIDPDF_VERSION
#define RABIDPDF_VERSION "0.0.0-unknown"
#endif

String PDFDocument::get_version() {
	return RABIDPDF_VERSION;
}

PDFDocument::~PDFDocument() {
	close();
}

void PDFDocument::_bind_methods() {
	ClassDB::bind_method(D_METHOD("open", "path", "password"), &PDFDocument::open, DEFVAL(""));
	ClassDB::bind_method(D_METHOD("open_from_buffer", "data", "password"), &PDFDocument::open_from_buffer, DEFVAL(""));
	ClassDB::bind_method(D_METHOD("close"), &PDFDocument::close);
	ClassDB::bind_method(D_METHOD("is_open"), &PDFDocument::is_open);
	ClassDB::bind_method(D_METHOD("get_page_count"), &PDFDocument::get_page_count);
	ClassDB::bind_method(D_METHOD("get_page_size", "index"), &PDFDocument::get_page_size);
	ClassDB::bind_method(D_METHOD("render_page", "index", "scale", "background"), &PDFDocument::render_page, DEFVAL(1.0), DEFVAL(Color(1, 1, 1, 1)));
	ClassDB::bind_method(D_METHOD("get_page_text", "index"), &PDFDocument::get_page_text);
	ClassDB::bind_method(D_METHOD("search", "query", "case_sensitive", "whole_word"), &PDFDocument::search, DEFVAL(false), DEFVAL(false));
	ClassDB::bind_method(D_METHOD("get_outline"), &PDFDocument::get_outline);
	ClassDB::bind_static_method("PDFDocument", D_METHOD("get_version"), &PDFDocument::get_version);
	ClassDB::bind_method(D_METHOD("get_last_error"), &PDFDocument::get_last_error);
}

Error PDFDocument::_finish_open(const char *) {
	if (!doc) {
		Error e = map_pdfium_error(FPDF_GetLastError(), last_error);
		buffer.clear();
		return e;
	}
	last_error = "";
	return OK;
}

Error PDFDocument::open(const String &p_path, const String &p_password) {
	// Read through Godot's FileAccess so res://, user:// and non-ASCII paths all work.
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ);
	if (f.is_null()) {
		last_error = "Cannot open file: " + p_path;
		return ERR_FILE_CANT_OPEN;
	}
	PackedByteArray data = f->get_buffer(f->get_length());
	f.unref();
	return open_from_buffer(data, p_password);
}

Error PDFDocument::open_from_buffer(const PackedByteArray &p_data, const String &p_password) {
	close();
	if (p_data.is_empty()) {
		last_error = "Empty buffer";
		return ERR_INVALID_DATA;
	}
	buffer = p_data;
	CharString pw = p_password.utf8();
	std::lock_guard<std::mutex> lock(pdfium_mutex());
	doc = FPDF_LoadMemDocument64(buffer.ptr(), buffer.size(), p_password.is_empty() ? nullptr : pw.get_data());
	return _finish_open("buffer");
}

void PDFDocument::close() {
	if (doc) {
		std::lock_guard<std::mutex> lock(pdfium_mutex());
		FPDF_CloseDocument(doc);
		doc = nullptr;
	}
	buffer.clear();
}

int PDFDocument::get_page_count() const {
	if (!doc) {
		return 0;
	}
	std::lock_guard<std::mutex> lock(pdfium_mutex());
	return FPDF_GetPageCount(doc);
}

Vector2 PDFDocument::get_page_size(int p_index) const {
	if (!doc) {
		return Vector2();
	}
	std::lock_guard<std::mutex> lock(pdfium_mutex());
	if (p_index < 0 || p_index >= FPDF_GetPageCount(doc)) {
		return Vector2();
	}
	FS_SIZEF size = {};
	if (!FPDF_GetPageSizeByIndexF(doc, p_index, &size)) {
		return Vector2();
	}
	return Vector2(size.width, size.height);
}

Ref<Image> PDFDocument::render_page(int p_index, double p_scale, const Color &p_background) {
	ERR_FAIL_COND_V_MSG(!doc, Ref<Image>(), "PDFDocument is not open.");
	ERR_FAIL_COND_V_MSG(p_scale <= 0.0, Ref<Image>(), "scale must be > 0.");

	std::lock_guard<std::mutex> lock(pdfium_mutex());
	ERR_FAIL_INDEX_V_MSG(p_index, FPDF_GetPageCount(doc), Ref<Image>(), "Page index out of range.");

	FPDF_PAGE page = FPDF_LoadPage(doc, p_index);
	if (!page) {
		last_error = "Failed to load page";
		ERR_FAIL_V_MSG(Ref<Image>(), last_error);
	}

	int w = (int)Math::ceil(FPDF_GetPageWidthF(page) * p_scale);
	int h = (int)Math::ceil(FPDF_GetPageHeightF(page) * p_scale);
	if (w < 1 || h < 1 || w > MAX_RENDER_DIM || h > MAX_RENDER_DIM) {
		FPDF_ClosePage(page);
		last_error = "Render size out of range: " + itos(w) + "x" + itos(h);
		ERR_FAIL_V_MSG(Ref<Image>(), last_error);
	}

	// BGRA bitmap (alpha-capable so a transparent background works).
	FPDF_BITMAP bmp = FPDFBitmap_Create(w, h, 1);
	if (!bmp) {
		FPDF_ClosePage(page);
		last_error = "Failed to allocate bitmap";
		ERR_FAIL_V_MSG(Ref<Image>(), last_error);
	}
	uint32_t fill = ((uint32_t)p_background.get_a8() << 24) | ((uint32_t)p_background.get_r8() << 16) | ((uint32_t)p_background.get_g8() << 8) | (uint32_t)p_background.get_b8();
	FPDFBitmap_FillRect(bmp, 0, 0, w, h, fill);
	FPDF_RenderPageBitmap(bmp, page, 0, 0, w, h, 0, FPDF_ANNOT | FPDF_LCD_TEXT);

	const uint8_t *src = (const uint8_t *)FPDFBitmap_GetBuffer(bmp);
	int stride = FPDFBitmap_GetStride(bmp);
	PackedByteArray out;
	out.resize((int64_t)w * h * 4);
	uint8_t *dst = out.ptrw();
	for (int y = 0; y < h; y++) {
		const uint8_t *s = src + (size_t)y * stride;
		uint8_t *d = dst + (size_t)y * w * 4;
		for (int x = 0; x < w; x++) { // BGRA -> RGBA
			d[0] = s[2];
			d[1] = s[1];
			d[2] = s[0];
			d[3] = s[3];
			s += 4;
			d += 4;
		}
	}
	FPDFBitmap_Destroy(bmp);
	FPDF_ClosePage(page);
	return Image::create_from_data(w, h, false, Image::FORMAT_RGBA8, out);
}

// Collapse all runs of whitespace (including newlines) to single spaces.
static String normalize_whitespace(const String &p_text) {
	String out;
	bool pending_space = false;
	for (int i = 0; i < p_text.length(); i++) {
		char32_t ch = p_text[i];
		if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == 0xA0) {
			pending_space = !out.is_empty();
		} else {
			if (pending_space) {
				out += " ";
				pending_space = false;
			}
			out += String::chr(ch);
		}
	}
	return out;
}

// Reads p_count characters starting at p_start from a PDFium text page. Caller holds the lock.
static String read_text_range(FPDF_TEXTPAGE p_text, int p_start, int p_count) {
	if (p_count <= 0) {
		return String();
	}
	std::vector<char16_t> buf((size_t)p_count + 1);
	int written = FPDFText_GetText(p_text, p_start, p_count, reinterpret_cast<unsigned short *>(buf.data()));
	if (written <= 1) {
		return String();
	}
	// PDFium emits U+FFFE for line-end hyphenation; drop it so words rejoin ("ordi-nary" -> "ordinary" is not restored, but no junk glyph remains).
	std::vector<char16_t> clean;
	clean.reserve(written);
	for (int i = 0; i < written - 1; i++) {
		if (buf[i] != 0xFFFE) {
			clean.push_back(buf[i]);
		}
	}
	return String::utf16(clean.data(), (int64_t)clean.size());
}

String PDFDocument::get_page_text(int p_index) const {
	if (!doc) {
		return String();
	}
	std::lock_guard<std::mutex> lock(pdfium_mutex());
	if (p_index < 0 || p_index >= FPDF_GetPageCount(doc)) {
		return String();
	}
	FPDF_PAGE page = FPDF_LoadPage(doc, p_index);
	if (!page) {
		return String();
	}
	String result;
	FPDF_TEXTPAGE text = FPDFText_LoadPage(page);
	if (text) {
		result = read_text_range(text, 0, FPDFText_CountChars(text));
		FPDFText_ClosePage(text);
	}
	FPDF_ClosePage(page);
	return result;
}

Array PDFDocument::search(const String &p_query, bool p_case_sensitive, bool p_whole_word) const {
	Array results;
	String query = p_query.strip_edges();
	if (!doc || query.is_empty()) {
		return results;
	}
	Char16String q16 = query.utf16();
	unsigned long flags = (p_case_sensitive ? FPDF_MATCHCASE : 0) | (p_whole_word ? FPDF_MATCHWHOLEWORD : 0);
	const int SNIPPET_BEFORE = 40;
	const int SNIPPET_AFTER = 80;

	int page_count = get_page_count();
	for (int i = 0; i < page_count; i++) {
		// Lock per page so a long search does not starve other documents.
		std::lock_guard<std::mutex> lock(pdfium_mutex());
		FPDF_PAGE page = FPDF_LoadPage(doc, i);
		if (!page) {
			continue;
		}
		FPDF_TEXTPAGE text = FPDFText_LoadPage(page);
		if (text) {
			FPDF_SCHHANDLE sch = FPDFText_FindStart(text, reinterpret_cast<const unsigned short *>(q16.get_data()), flags, 0);
			if (sch) {
				int matches = 0;
				int first_index = 0;
				int first_len = 0;
				while (FPDFText_FindNext(sch)) {
					if (matches == 0) {
						first_index = FPDFText_GetSchResultIndex(sch);
						first_len = FPDFText_GetSchCount(sch);
					}
					matches++;
				}
				if (matches > 0) {
					int total = FPDFText_CountChars(text);
					int start = MAX(0, first_index - SNIPPET_BEFORE);
					int len = MIN(total - start, (first_index - start) + first_len + SNIPPET_AFTER);
					String snippet = normalize_whitespace(read_text_range(text, start, len));
					if (start > 0) {
						snippet = "..." + snippet;
					}
					if (start + len < total) {
						snippet += "...";
					}
					Dictionary d;
					d["page"] = i;
					d["count"] = matches;
					d["snippet"] = snippet;
					results.push_back(d);
				}
				FPDFText_FindClose(sch);
			}
			FPDFText_ClosePage(text);
		}
		FPDF_ClosePage(page);
	}
	return results;
}

static String bookmark_title(FPDF_BOOKMARK p_bookmark) {
	unsigned long bytes = FPDFBookmark_GetTitle(p_bookmark, nullptr, 0); // includes the UTF-16 terminator
	if (bytes <= 2) {
		return String();
	}
	std::vector<char16_t> buf(bytes / 2);
	FPDFBookmark_GetTitle(p_bookmark, buf.data(), bytes);
	return String::utf16(buf.data(), (int64_t)buf.size() - 1);
}

static int bookmark_page(FPDF_DOCUMENT p_doc, FPDF_BOOKMARK p_bookmark) {
	FPDF_DEST dest = FPDFBookmark_GetDest(p_doc, p_bookmark);
	if (!dest) {
		FPDF_ACTION action = FPDFBookmark_GetAction(p_bookmark);
		if (action && FPDFAction_GetType(action) == PDFACTION_GOTO) {
			dest = FPDFAction_GetDest(p_doc, action);
		}
	}
	return dest ? FPDFDest_GetDestPageIndex(p_doc, dest) : -1; // -1: no in-document target
}

// Caller holds the lock. Depth and node limits guard against malformed, self-referencing outlines.
static Array read_outline_level(FPDF_DOCUMENT p_doc, FPDF_BOOKMARK p_parent, int p_depth, int &r_budget) {
	Array items;
	const int MAX_DEPTH = 32;
	if (p_depth > MAX_DEPTH) {
		return items;
	}
	for (FPDF_BOOKMARK b = FPDFBookmark_GetFirstChild(p_doc, p_parent); b && r_budget > 0; b = FPDFBookmark_GetNextSibling(p_doc, b)) {
		r_budget--;
		Dictionary d;
		d["title"] = bookmark_title(b);
		d["page"] = bookmark_page(p_doc, b);
		d["children"] = read_outline_level(p_doc, b, p_depth + 1, r_budget);
		items.push_back(d);
	}
	return items;
}

Array PDFDocument::get_outline() const {
	if (!doc) {
		return Array();
	}
	std::lock_guard<std::mutex> lock(pdfium_mutex());
	int budget = 100000;
	return read_outline_level(doc, nullptr, 0, budget);
}
