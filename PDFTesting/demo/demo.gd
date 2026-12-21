extends Control

func _ready() -> void:
	$PDFView.open_pdf("res://demo/sample.pdf")
