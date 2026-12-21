#include "pdf_document.h"

#include <fpdfview.h>

#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <mutex>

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
