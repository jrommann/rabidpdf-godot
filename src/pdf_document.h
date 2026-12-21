#pragma once

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector2.hpp>

typedef struct fpdf_document_t__ *FPDF_DOCUMENT;

class PDFDocument : public godot::RefCounted {
	GDCLASS(PDFDocument, godot::RefCounted)

	FPDF_DOCUMENT doc = nullptr;
	godot::PackedByteArray buffer; // must outlive doc when loaded from memory
	godot::String last_error;

	godot::Error _finish_open(const char *p_what);

protected:
	static void _bind_methods();

public:
	PDFDocument() {}
	~PDFDocument();

	godot::Error open(const godot::String &p_path, const godot::String &p_password = "");
	godot::Error open_from_buffer(const godot::PackedByteArray &p_data, const godot::String &p_password = "");
	void close();
	bool is_open() const { return doc != nullptr; }

	int get_page_count() const;
	godot::Vector2 get_page_size(int p_index) const;
	godot::Ref<godot::Image> render_page(int p_index, double p_scale = 1.0, const godot::Color &p_background = godot::Color(1, 1, 1, 1));
	godot::String get_page_text(int p_index) const;
	godot::Array search(const godot::String &p_query, bool p_case_sensitive = false, bool p_whole_word = false) const;
	godot::Array get_outline() const;
	static godot::String get_version();
	godot::String get_last_error() const { return last_error; }
};
