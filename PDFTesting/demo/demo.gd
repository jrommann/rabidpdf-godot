extends Control

var doc := PDFDocument.new()
var page := 0

@onready var rect: TextureRect = $VBox/Page
@onready var label: Label = $VBox/Bar/Label

func _ready() -> void:
	var err := doc.open("res://demo/sample.pdf")
	print("open: ", error_string(err), " pages=", doc.get_page_count(), " size=", doc.get_page_size(0))
	print("bad open: ", error_string(PDFDocument.new().open("res://nope.pdf")))
	$VBox/Bar/Prev.pressed.connect(func(): _show(page - 1))
	$VBox/Bar/Next.pressed.connect(func(): _show(page + 1))
	_show(0)

func _show(i: int) -> void:
	if i < 0 or i >= doc.get_page_count():
		return
	page = i
	var img := doc.render_page(i, 2.0)
	rect.texture = ImageTexture.create_from_image(img)
	label.text = "Page %d / %d" % [i + 1, doc.get_page_count()]
