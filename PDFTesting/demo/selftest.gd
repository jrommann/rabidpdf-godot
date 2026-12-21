extends SceneTree
func _init() -> void:
	var d := PDFDocument.new()
	d.open("res://demo/sample.pdf")
	for s in [0.5, 1.0, 2.0]:
		var img := d.render_page(1, s)
		var nonwhite := 0
		for y in img.get_height():
			for x in img.get_width():
				if img.get_pixel(x, y) != Color.WHITE: nonwhite += 1
		print("scale ", s, " -> ", img.get_size(), " nonwhite=", nonwhite)
	d.render_page(0, 2.0).save_png("res://demo/page0.png")
	print("oob: ", d.render_page(9))
	for i in 100:
		var t := PDFDocument.new()
		t.open("res://demo/sample.pdf"); t.render_page(0); t.close()
	print("garbage: ", error_string(d.open_from_buffer(PackedByteArray([1,2,3]))), " / ", d.get_last_error())
	quit()
