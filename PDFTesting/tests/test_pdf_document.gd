extends GdUnitTestSuite

const SAMPLE := "res://addons/rabidpdf/demo/sample.pdf"

var doc: PDFDocument

func before_test() -> void:
	doc = PDFDocument.new()

func after_test() -> void:
	doc.close()

func _count_non_white(img: Image) -> int:
	var n := 0
	for y in img.get_height():
		for x in img.get_width():
			if img.get_pixel(x, y) != Color.WHITE:
				n += 1
	return n

func test_class_registered() -> void:
	assert_bool(ClassDB.class_exists("PDFDocument")).is_true()

func test_closed_document_defaults() -> void:
	assert_bool(doc.is_open()).is_false()
	assert_int(doc.get_page_count()).is_equal(0)
	assert_vector(doc.get_page_size(0)).is_equal(Vector2.ZERO)

func test_open_valid_file() -> void:
	assert_int(doc.open(SAMPLE)).is_equal(OK)
	assert_bool(doc.is_open()).is_true()
	assert_int(doc.get_page_count()).is_equal(2)
	assert_str(doc.get_last_error()).is_empty()

func test_open_with_unneeded_password() -> void:
	assert_int(doc.open(SAMPLE, "secret")).is_equal(OK)

func test_open_missing_file() -> void:
	assert_int(doc.open("res://does_not_exist.pdf")).is_equal(ERR_FILE_CANT_OPEN)
	assert_bool(doc.is_open()).is_false()
	assert_str(doc.get_last_error()).is_not_empty()

func test_open_from_buffer() -> void:
	var bytes := FileAccess.get_file_as_bytes(SAMPLE)
	assert_int(doc.open_from_buffer(bytes)).is_equal(OK)
	assert_int(doc.get_page_count()).is_equal(2)

func test_open_empty_buffer() -> void:
	assert_int(doc.open_from_buffer(PackedByteArray())).is_equal(ERR_INVALID_DATA)

func test_open_garbage_buffer() -> void:
	assert_int(doc.open_from_buffer(PackedByteArray([1, 2, 3, 4]))).is_equal(ERR_FILE_CORRUPT)
	assert_bool(doc.is_open()).is_false()
	assert_str(doc.get_last_error()).is_not_empty()

func test_failed_open_closes_previous_document() -> void:
	doc.open(SAMPLE)
	doc.open_from_buffer(PackedByteArray([1, 2, 3]))
	assert_bool(doc.is_open()).is_false()

func test_page_size() -> void:
	doc.open(SAMPLE)
	assert_vector(doc.get_page_size(0)).is_equal(Vector2(400, 300))
	assert_vector(doc.get_page_size(1)).is_equal(Vector2(400, 300))
	assert_vector(doc.get_page_size(2)).is_equal(Vector2.ZERO)
	assert_vector(doc.get_page_size(-1)).is_equal(Vector2.ZERO)

func test_render_scales(scale: float, expected: Vector2i, test_parameters := [
		[0.5, Vector2i(200, 150)],
		[1.0, Vector2i(400, 300)],
		[2.0, Vector2i(800, 600)],
]) -> void:
	doc.open(SAMPLE)
	var img := doc.render_page(0, scale)
	assert_object(img).is_not_null()
	assert_vector(img.get_size()).is_equal(expected)
	assert_int(img.get_format()).is_equal(Image.FORMAT_RGBA8)
	assert_int(_count_non_white(img)).is_greater(0)

func test_render_shows_red_rectangle() -> void:
	doc.open(SAMPLE)
	var img := doc.render_page(0, 1.0)
	# Red box spans x 40..160, y 60..100 from the bottom of a 300pt page.
	assert_that(img.get_pixel(100, 300 - 80)).is_equal(Color.RED)
	assert_that(img.get_pixel(5, 5)).is_equal(Color.WHITE)

func test_render_transparent_background() -> void:
	doc.open(SAMPLE)
	var img := doc.render_page(0, 1.0, Color(0, 0, 0, 0))
	assert_float(img.get_pixel(5, 5).a).is_equal(0.0)

func test_render_custom_background() -> void:
	doc.open(SAMPLE)
	var img := doc.render_page(0, 1.0, Color(0, 0, 1, 1))
	assert_that(img.get_pixel(5, 5)).is_equal(Color(0, 0, 1, 1))

func test_render_out_of_range_page() -> void:
	doc.open(SAMPLE)
	assert_object(doc.render_page(99)).is_null()
	assert_object(doc.render_page(-1)).is_null()

func test_render_invalid_scale() -> void:
	doc.open(SAMPLE)
	assert_object(doc.render_page(0, 0.0)).is_null()
	assert_object(doc.render_page(0, -1.0)).is_null()

func test_render_oversize_rejected() -> void:
	doc.open(SAMPLE)
	assert_object(doc.render_page(0, 1000.0)).is_null()
	assert_str(doc.get_last_error()).contains("out of range")

func test_render_when_closed() -> void:
	assert_object(doc.render_page(0)).is_null()

func test_close_is_idempotent_and_reopenable() -> void:
	doc.open(SAMPLE)
	doc.close()
	doc.close()
	assert_bool(doc.is_open()).is_false()
	assert_int(doc.open(SAMPLE)).is_equal(OK)
	assert_int(doc.get_page_count()).is_equal(2)

func test_repeated_open_render_close() -> void:
	for i in 100:
		var d := PDFDocument.new()
		assert_int(d.open(SAMPLE)).is_equal(OK)
		assert_object(d.render_page(i % 2)).is_not_null()
		d.close()

func test_independent_documents() -> void:
	var other := PDFDocument.new()
	doc.open(SAMPLE)
	other.open(SAMPLE)
	doc.close()
	assert_int(other.get_page_count()).is_equal(2)
	assert_object(other.render_page(1)).is_not_null()

# --- text extraction and search -------------------------------------------

func test_get_page_text() -> void:
	doc.open(SAMPLE)
	assert_str(doc.get_page_text(0)).contains("Hello RabidPDF page 1")
	assert_str(doc.get_page_text(1)).contains("Second page")

func test_get_page_text_invalid() -> void:
	assert_str(doc.get_page_text(0)).is_empty() # closed
	doc.open(SAMPLE)
	assert_str(doc.get_page_text(-1)).is_empty()
	assert_str(doc.get_page_text(99)).is_empty()

func test_search_finds_matching_page_only() -> void:
	doc.open(SAMPLE)
	var r := doc.search("second")
	assert_int(r.size()).is_equal(1)
	assert_int(r[0]["page"]).is_equal(1)
	assert_int(r[0]["count"]).is_equal(1)
	assert_str(r[0]["snippet"]).contains("Second page")

func test_search_multiple_pages() -> void:
	doc.open(SAMPLE)
	var r := doc.search("page")
	assert_int(r.size()).is_equal(2)
	assert_int(r[0]["page"]).is_equal(0)
	assert_int(r[1]["page"]).is_equal(1)

func test_search_case_sensitive() -> void:
	doc.open(SAMPLE)
	assert_int(doc.search("rabidpdf").size()).is_equal(1)
	assert_int(doc.search("rabidpdf", true).size()).is_equal(0)
	assert_int(doc.search("RabidPDF", true).size()).is_equal(1)

func test_search_whole_word() -> void:
	doc.open(SAMPLE)
	assert_int(doc.search("Rabid").size()).is_equal(1)
	assert_int(doc.search("Rabid", false, true).size()).is_equal(0)

func test_search_no_match_and_empty_query() -> void:
	doc.open(SAMPLE)
	assert_int(doc.search("zzzqqq").size()).is_equal(0)
	assert_int(doc.search("").size()).is_equal(0)
	assert_int(doc.search("   ").size()).is_equal(0)

func test_search_when_closed() -> void:
	assert_int(doc.search("page").size()).is_equal(0)

# --- table of contents -----------------------------------------------------

func test_outline_structure() -> void:
	doc.open(SAMPLE)
	var o := doc.get_outline()
	assert_int(o.size()).is_equal(2)
	assert_str(o[0]["title"]).is_equal("Chapter 1")
	assert_int(o[0]["page"]).is_equal(0)
	assert_int(o[0]["children"].size()).is_equal(1)
	assert_str(o[0]["children"][0]["title"]).is_equal("Section 1.1")
	assert_int(o[0]["children"][0]["page"]).is_equal(0)
	assert_str(o[1]["title"]).is_equal("Chapter 2")
	assert_int(o[1]["page"]).is_equal(1)
	assert_int(o[1]["children"].size()).is_equal(0)

func test_outline_closed_document() -> void:
	assert_int(doc.get_outline().size()).is_equal(0)

func test_outline_missing_in_pdf() -> void:
	# Minimal PDF without /Outlines.
	var pdf := "%PDF-1.4\n1 0 obj\n<< /Type /Catalog /Pages 2 0 R >>\nendobj\n2 0 obj\n<< /Type /Pages /Kids [3 0 R] /Count 1 >>\nendobj\n3 0 obj\n<< /Type /Page /Parent 2 0 R /MediaBox [0 0 100 100] >>\nendobj\ntrailer\n<< /Root 1 0 R /Size 4 >>\n%%EOF\n"
	assert_int(doc.open_from_buffer(pdf.to_utf8_buffer())).is_equal(OK)
	assert_int(doc.get_outline().size()).is_equal(0)

# --- version ---------------------------------------------------------------

func test_version_is_semver() -> void:
	var rx := RegEx.create_from_string("^\\d+\\.\\d+\\.\\d+$")
	assert_object(rx.search(PDFDocument.get_version())).is_not_null()

func test_version_matches_plugin_cfg() -> void:
	var cfg := ConfigFile.new()
	assert_int(cfg.load("res://addons/rabidpdf/plugin.cfg")).is_equal(OK)
	assert_str(cfg.get_value("plugin", "version")).is_equal(PDFDocument.get_version())

func test_version_matches_version_file() -> void:
	var path := ProjectSettings.globalize_path("res://").path_join("../VERSION").simplify_path()
	assert_bool(FileAccess.file_exists(path)).is_true()
	assert_str(FileAccess.get_file_as_string(path).strip_edges()).is_equal(PDFDocument.get_version())
