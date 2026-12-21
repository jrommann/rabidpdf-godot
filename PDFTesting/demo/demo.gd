extends Control

var doc := PDFDocument.new()
var page := 0

@onready var rect: TextureRect = $VBox/Page
@onready var label: Label = $VBox/Bar/Label
@onready var dialog: FileDialog = $FileDialog

func _ready() -> void:
	$VBox/Bar/Open.pressed.connect(dialog.popup_centered_ratio.bind(0.7))
	dialog.file_selected.connect(_open)
	$VBox/Bar/Prev.pressed.connect(func(): _show(page - 1))
	$VBox/Bar/Next.pressed.connect(func(): _show(page + 1))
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
	_show(0)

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
