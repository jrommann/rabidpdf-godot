#include "register_types.h"

#include "pdf_document.h"

#include <fpdfview.h>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/godot.hpp>

using namespace godot;

void initialize_rabidpdf_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
	FPDF_LIBRARY_CONFIG config = {};
	config.version = 2;
	FPDF_InitLibraryWithConfig(&config);
	GDREGISTER_CLASS(PDFDocument);
}

void uninitialize_rabidpdf_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
	FPDF_DestroyLibrary();
}

extern "C" {
GDExtensionBool GDE_EXPORT rabidpdf_library_init(GDExtensionInterfaceGetProcAddress p_get_proc_address, GDExtensionClassLibraryPtr p_library, GDExtensionInitialization *r_initialization) {
	GDExtensionBinding::InitObject init_obj(p_get_proc_address, p_library, r_initialization);
	init_obj.register_initializer(initialize_rabidpdf_module);
	init_obj.register_terminator(uninitialize_rabidpdf_module);
	init_obj.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);
	return init_obj.init();
}
}
