extends Control

var doc := PDFDocument.new()
var page := 0

@onready var rect: TextureRect = $VBox/Body/Page
@onready var label: Label = $VBox/Bar/Label
@onready var dialog: FileDialog = $FileDialog
@onready var query: LineEdit = $VBox/SearchBar/Query
@onready var match_case: CheckBox = $VBox/SearchBar/MatchCase
@onready var whole_word: CheckBox = $VBox/SearchBar/WholeWord
@onready var status: Label = $VBox/SearchBar/Status
@onready var results: ItemList = $VBox/Body/Results

func _ready() -> void:
	$VBox/Bar/Open.pressed.connect(dialog.popup_centered_ratio.bind(0.7))
	dialog.file_selected.connect(_open)
	$VBox/Bar/Prev.pressed.connect(func(): _show(page - 1))
	$VBox/Bar/Next.pressed.connect(func(): _show(page + 1))
	$VBox/SearchBar/Search.pressed.connect(_search)
	query.text_submitted.connect(func(_t): _search())
	results.item_selected.connect(_on_result_selected)
	_open("res://demo/sample.pdf")

func _open(path: String) -> void:
	# Open into a fresh document so a failed open keeps the current one on screen.
	var new_doc := PDFDocument.new()
	var err := new_doc.open(path)
	if err != OK:
		label.text = "Could not open %s: %s" % [path.get_file(), new_doc.get_last_error()]
		return
	doc = new_doc
	print("opened ", path, " pages=", doc.get_page_count())
	results.clear()
	status.text = ""
	_show(0)

func _search() -> void:
	results.clear()
	var q := query.text.strip_edges()
	if q.is_empty():
		status.text = ""
		return
	var hits := doc.search(q, match_case.button_pressed, whole_word.button_pressed)
	var total := 0
	for h in hits:
		total += h["count"]
		var idx := results.add_item("p. %d  (%d)  %s" % [h["page"] + 1, h["count"], h["snippet"]])
		results.set_item_metadata(idx, h["page"])
		results.set_item_tooltip(idx, h["snippet"])
	status.text = "%d matches on %d pages" % [total, hits.size()] if hits.size() > 0 else "No matches"
	if hits.size() > 0:
		results.select(0)
		_on_result_selected(0)

func _on_result_selected(index: int) -> void:
	_show(results.get_item_metadata(index))

func _show(i: int) -> void:
	if i < 0 or i >= doc.get_page_count():
		return
	page = i
	var img := doc.render_page(i, 2.0)
	if img == null:
		label.text = doc.get_last_error()
		return
	rect.texture = ImageTexture.create_from_image(img)
	label.text = "Page %d / %d" % [i + 1, doc.get_page_count()]
