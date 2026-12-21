class_name PDFView
extends Control
## A self-contained PDF viewer: page view, page spinner, table of contents and search.

signal opened(path: String)

## Optional PDF to open when the view becomes ready.
@export_file("*.pdf") var initial_path := ""

var doc := PDFDocument.new()
var page := 0

const MIN_QUERY_LENGTH := 2
const SEARCH_DELAY := 0.25 # seconds of typing pause before a live search runs

var _search_timer := Timer.new()

@onready var rect: TextureRect = $VBox/Body/Page
@onready var label: Label = $VBox/Bar/Label # error messages only
@onready var page_spin: SpinBox = $VBox/Bar/PageSpin
@onready var total_pages: Label = $VBox/Bar/TotalPages
@onready var dialog: FileDialog = $FileDialog
@onready var query: LineEdit = $VBox/SearchBar/Query
@onready var match_case: CheckBox = $VBox/SearchBar/MatchCase
@onready var whole_word: CheckBox = $VBox/SearchBar/WholeWord
@onready var status: Label = $VBox/SearchBar/Status
@onready var side: TabContainer = $VBox/Body/Side
@onready var contents: Tree = $VBox/Body/Side/Contents
@onready var results: ItemList = $VBox/Body/Side/Search
@onready var page_text: TextEdit = $VBox/Body/Side/Text

func _ready() -> void:
	$VBox/Bar/Open.pressed.connect(dialog.popup_centered_ratio.bind(0.7))
	dialog.file_selected.connect(open_pdf)
	$VBox/Bar/Prev.pressed.connect(func(): _show(page - 1))
	$VBox/Bar/Next.pressed.connect(func(): _show(page + 1))
	_search_timer.one_shot = true
	_search_timer.wait_time = SEARCH_DELAY
	_search_timer.timeout.connect(_search.bind(false))
	add_child(_search_timer)
	# Live search: wait for a short typing pause so a long PDF isn't searched on every keystroke.
	query.text_changed.connect(func(_t): _search_timer.start())
	match_case.toggled.connect(func(_on): _search(false))
	whole_word.toggled.connect(func(_on): _search(false))
	# Enter or the button search immediately and jump to the first result.
	$VBox/SearchBar/Search.pressed.connect(_search.bind(true))
	query.text_submitted.connect(func(_t): _search(true))
	results.item_selected.connect(_on_result_selected)
	rect.gui_input.connect(_on_page_input)
	contents.item_selected.connect(_on_contents_selected)
	# Only typing or using the spinner arrows emits this; every other page change
	# goes through _show(), which updates the spinner with set_value_no_signal().
	page_spin.value_changed.connect(func(v: float): _show(int(v) - 1))
	if not initial_path.is_empty():
		open_pdf(initial_path)

func open_pdf(path: String) -> void:
	# Open into a fresh document so a failed open keeps the current one on screen.
	var new_doc := PDFDocument.new()
	var err := new_doc.open(path)
	if err != OK:
		label.text = "Could not open %s: %s" % [path.get_file(), new_doc.get_last_error()]
		return
	doc = new_doc
	var count := doc.get_page_count()
	page_spin.max_value = count
	total_pages.text = "/ %d" % count
	print("opened ", path, " pages=", doc.get_page_count())
	opened.emit(path)
	results.clear()
	status.text = ""
	_build_contents()
	page_text.text = "" # cleared in case the new document has no pages
	_show(0)

# Fills the Tree from doc.get_outline(); each item's metadata is its target page (-1 = none).
func _build_contents() -> void:
	contents.clear()
	var root := contents.create_item() # hidden root
	var outline := doc.get_outline()
	if outline.is_empty():
		var none := contents.create_item(root)
		none.set_text(0, "(No table of contents)")
		none.set_selectable(0, false)
		return
	_add_outline_items(root, outline, 0)

func _add_outline_items(parent: TreeItem, entries: Array, depth: int) -> void:
	for e in entries:
		var item := contents.create_item(parent)
		var target: int = e["page"]
		item.set_text(0, e["title"] if target < 0 else "%s  (p. %d)" % [e["title"], target + 1])
		item.set_metadata(0, target)
		item.set_selectable(0, target >= 0)
		_add_outline_items(item, e["children"], depth + 1)
		item.collapsed = depth >= 1 # top level open, deeper levels collapsed

func _on_contents_selected() -> void:
	var item := contents.get_selected()
	if item:
		_show(item.get_metadata(0))

func _search(jump_to_first: bool) -> void:
	_search_timer.stop()
	results.clear()
	var q := query.text.strip_edges()
	if q.is_empty():
		status.text = ""
		return
	if q.length() < MIN_QUERY_LENGTH:
		status.text = "Type at least %d characters" % MIN_QUERY_LENGTH
		return
	side.current_tab = side.get_tab_idx_from_control(results)
	var hits := doc.search(q, match_case.button_pressed, whole_word.button_pressed)
	var total := 0
	for h in hits:
		total += h["count"]
		var idx := results.add_item("Page %d  (%d)" % [h["page"] + 1, h["count"]])
		results.set_item_metadata(idx, h["page"])
	status.text = "%d matches on %d pages" % [total, hits.size()] if hits.size() > 0 else "No matches"
	# Live searches leave the page alone so it doesn't flip while typing.
	if jump_to_first and hits.size() > 0:
		results.select(0)
		_on_result_selected(0)

# Mouse wheel over the page: up = previous page, down = next page.
func _on_page_input(event: InputEvent) -> void:
	if event is InputEventMouseButton and event.pressed:
		if event.button_index == MOUSE_BUTTON_WHEEL_UP:
			_show(page - 1)
			rect.accept_event()
		elif event.button_index == MOUSE_BUTTON_WHEEL_DOWN:
			_show(page + 1)
			rect.accept_event()

func _on_result_selected(index: int) -> void:
	_show(results.get_item_metadata(index))

func _show(i: int) -> void:
	if i < 0 or i >= doc.get_page_count():
		return
	page = i
	page_text.text = doc.get_page_text(i)
	page_text.scroll_vertical = 0
	var img := doc.render_page(i, 2.0)
	if img == null:
		label.text = doc.get_last_error()
		return
	rect.texture = ImageTexture.create_from_image(img)
	label.text = ""
	page_spin.set_value_no_signal(i + 1)
