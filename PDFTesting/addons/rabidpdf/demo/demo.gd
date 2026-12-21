extends Control
## Five independent PDF viewers, one per tab. Each tab has its own PDFDocument,
## search, table of contents and Open button; a tab is titled after its file.

const MAX_TITLE_LENGTH := 24

@onready var tabs: TabContainer = $VBox/Tabs
@onready var version_label: Label = $VBox/Version

func _ready() -> void:
	version_label.text = "RabidPDF v%s" % PDFDocument.get_version()
	for i in tabs.get_tab_count():
		var view := tabs.get_tab_control(i) as PDFView
		view.opened.connect(_on_view_opened.bind(i))
	# Tab 1 starts with the bundled sample; the others wait for Open PDF...
	(tabs.get_tab_control(0) as PDFView).open_pdf("res://addons/rabidpdf/demo/sample.pdf")

func _on_view_opened(path: String, tab_index: int) -> void:
	var title := path.get_file().get_basename()
	if title.length() > MAX_TITLE_LENGTH:
		title = title.left(MAX_TITLE_LENGTH - 1) + "…"
	tabs.set_tab_title(tab_index, title)
	tabs.set_tab_tooltip(tab_index, path)
