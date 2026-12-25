/**************************************************************************/
/*  gdscript_test_runner_suite.h                                          */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#pragma once

#include "../gdscript_cache.h"
#include "../gdscript_parser.h"
#include "gdscript_test_runner.h"

#include "core/io/file_access.h"
#include "core/io/resource_loader.h"
#include "core/io/resource_saver.h"
#include "scene/main/node.h"
#include "scene/resources/packed_scene.h"
#include "tests/test_macros.h"
#include "tests/test_utils.h"

#ifdef TOOLS_ENABLED
#include "core/os/os.h"
#endif

namespace GDScriptTests {

class TestGDScriptCacheAccessor {
public:
	static bool has_shallow(String p_path) {
		return GDScriptCache::singleton->shallow_gdscript_cache.has(p_path);
	}

	static bool has_full(String p_path) {
		return GDScriptCache::singleton->full_gdscript_cache.has(p_path);
	}
};

// TODO: Handle some cases failing on release builds. See: https://github.com/godotengine/godot/pull/88452
#ifdef TOOLS_ENABLED
TEST_SUITE("[Modules][GDScript]") {
	TEST_CASE("Script compilation and runtime") {
		bool print_filenames = OS::get_singleton()->get_cmdline_args().find("--print-filenames") != nullptr;
		bool use_binary_tokens = OS::get_singleton()->get_cmdline_args().find("--use-binary-tokens") != nullptr;
		GDScriptTestRunner runner("modules/gdscript/tests/scripts", print_filenames, use_binary_tokens);
		int fail_count = runner.run_tests();
		INFO("Make sure `*.out` files have expected results.");
		REQUIRE_MESSAGE(fail_count == 0, "All GDScript tests should pass.");
	}
}
#endif // TOOLS_ENABLED

TEST_CASE("[Modules][GDScript] Load source code dynamically and run it") {
	GDScriptLanguage::get_singleton()->init();
	Ref<GDScript> gdscript = memnew(GDScript);
	gdscript->set_source_code(R"(
extends RefCounted

func _init():
	set_meta("result", 42)
)");
	// A spurious `Condition "err" is true` message is printed (despite parsing being successful and returning `OK`).
	// Silence it.
	ERR_PRINT_OFF;
	const Error error = gdscript->reload();
	ERR_PRINT_ON;
	CHECK_MESSAGE(error == OK, "The script should parse successfully.");

	// Run the script by assigning it to a reference-counted object.
	Ref<RefCounted> ref_counted = memnew(RefCounted);
	ref_counted->set_script(gdscript);
	CHECK_MESSAGE(int(ref_counted->get_meta("result")) == 42, "The script should assign object metadata successfully.");
}

#ifdef TOOLS_ENABLED
TEST_CASE("[Modules][GDScript] Placeholder instances keep the values of exported packed arrays") {
	GDScriptLanguage::get_singleton()->init();
	Ref<GDScript> gdscript = memnew(GDScript);
	gdscript->set_source_code(R"(
extends RefCounted

@export var empty: PackedStringArray = []
@export var filled: PackedStringArray = ["default"]
@export var floats: PackedFloat32Array = [1, 2]
@export var untouched: Array[String] = ["default"]
@export var typed_empty: Array[Color] = []
@export var typed_none: Array[int]
)");
	Ref<RefCounted> object = memnew(RefCounted);
	Ref<RefCounted> other = memnew(RefCounted);
	object->set_script_instance(gdscript->placeholder_instance_create(object.ptr()));
	other->set_script_instance(gdscript->placeholder_instance_create(other.ptr()));

	SUBCASE("The default value has the type of the variable") {
		Variant value;
		CHECK(gdscript->get_property_default_value("empty", value));
		CHECK_EQ(value, Variant(PackedStringArray()));
		CHECK(gdscript->get_property_default_value("filled", value));
		CHECK_EQ(value, Variant(PackedStringArray({ "default" })));
		CHECK(gdscript->get_property_default_value("floats", value));
		CHECK_EQ(value, Variant(PackedFloat32Array({ 1.0, 2.0 })));
		CHECK(gdscript->get_property_default_value("untouched", value));
		CHECK_EQ(value.get_type(), Variant::ARRAY);
		CHECK_EQ(Array(value).get_typed_builtin(), Variant::STRING);
	}

	SUBCASE("A value that differs from the default value is kept") {
		object->set("empty", PackedStringArray({ "value" }));
		object->set("filled", PackedStringArray());
		CHECK_EQ(object->get("empty"), Variant(PackedStringArray({ "value" })));
		CHECK_EQ(object->get("filled"), Variant(PackedStringArray()));
	}

	SUBCASE("An untyped array from an older scene file is kept") {
		object->set("empty", Array({ "value" }));
		CHECK_EQ(object->get("empty"), Variant(PackedStringArray({ "value" })));
		// 0.1 as a 32-bit float is not the same number. The running script accepts it too.
		object->set("floats", Array({ 0.1, 3 }));
		CHECK_EQ(object->get("floats"), Variant(PackedFloat32Array({ 0.1f, 3.0f })));
	}

	SUBCASE("A packed array for a typed array is not used, as in a running script") {
		Ref<RefCounted> running = memnew(RefCounted);
		CHECK_EQ(gdscript->reload(), OK);
		running->set_script_instance(gdscript->instance_create(running.ptr()));
		REQUIRE(running->get_script_instance());
		for (const Ref<RefCounted> &target : { object, running }) {
			CAPTURE(target->get_script_instance()->is_placeholder());
			target->set("untouched", PackedStringArray({ "value" }));
			target->set("typed_empty", PackedColorArray({ Color(1, 0, 0) }));
			target->set("typed_none", PackedStringArray({ "value" }));
			CHECK_EQ(target->get("untouched"), Variant(Array({ "default" })));
			CHECK_EQ(target->get("typed_empty"), Variant(Array()));
			CHECK_EQ(target->get("typed_none"), Variant(Array()));
		}
	}

	SUBCASE("A change in place does not reach the default value") {
		Variant value = object->get("filled");
		bool valid = false;
		value.set_indexed(0, "changed", valid, valid);
		CHECK_EQ(other->get("filled"), Variant(PackedStringArray({ "default" })));
		object->set("filled", value);
		CHECK_EQ(object->get("filled"), Variant(PackedStringArray({ "changed" })));
	}
}

TEST_CASE("[Modules][GDScript] Placeholder instances do not convert values of exported variables without a type") {
	GDScriptLanguage::get_singleton()->init();
	const String path = TestUtils::get_temp_path("untyped_export.gd");
	const String derived_path = TestUtils::get_temp_path("untyped_export_derived.gd");
	Ref<FileAccess> file = FileAccess::open(path, FileAccess::WRITE);
	REQUIRE(file.is_valid());
	file->store_string(R"(
extends RefCounted

@export var vector: Variant = Vector2i(1, 2)
@export var array: Variant = ["default"]
@export var packed: Variant = PackedStringArray(["default"])
@export var untyped = ["default"]
@export var inferred := Vector2(1, 2)
)");
	file = FileAccess::open(derived_path, FileAccess::WRITE);
	REQUIRE(file.is_valid());
	file->store_string(vformat("extends \"%s\"\n", path));
	file.unref();

	for (const String &script_path : { path, derived_path }) {
		CAPTURE(script_path);
		Ref<GDScript> gdscript = ResourceLoader::load(script_path);
		REQUIRE(gdscript.is_valid());
		Ref<RefCounted> object = memnew(RefCounted);
		object->set_script_instance(gdscript->placeholder_instance_create(object.ptr()));

		// The first value of the same type makes the property an override. Setting it again takes another path.
		object->set("vector", Vector2i(9, 9));
		object->set("vector", Vector2(1.5, 2.5));
		CHECK_EQ(object->get("vector"), Variant(Vector2(1.5, 2.5)));
		object->set("array", Array({ "first" }));
		object->set("array", PackedStringArray({ "second" }));
		CHECK_EQ(object->get("array"), Variant(PackedStringArray({ "second" })));
		object->set("packed", PackedStringArray({ "first" }));
		object->set("packed", Array({ "second" }));
		CHECK_EQ(object->get("packed"), Variant(Array({ "second" })));
		object->set("untyped", Array({ "first" }));
		object->set("untyped", PackedStringArray({ "second" }));
		CHECK_EQ(object->get("untyped"), Variant(PackedStringArray({ "second" })));
		// The type of this one is static.
		object->set("inferred", Vector2i(3, 4));
		CHECK_EQ(object->get("inferred"), Variant(Vector2(3, 4)));
	}
}

static String get_stored_properties(Node *p_root, int p_node) {
	Ref<PackedScene> packed_scene = memnew(PackedScene);
	CHECK_EQ(packed_scene->pack(p_root), OK);
	const Ref<SceneState> state = packed_scene->get_state();
	String result;
	for (int i = 0; i < state->get_node_property_count(p_node); i++) {
		result += vformat("%s=%s;", state->get_node_property_name(p_node, i), state->get_node_property_value(p_node, i).get_construct_string());
	}
	return result;
}

TEST_CASE("[Modules][GDScript][Editor] Scenes do not override a plain array that their base scene stores for a packed array") {
	GDScriptLanguage::get_singleton()->init();
	const bool scripting_enabled = ScriptServer::is_scripting_enabled();
	ScriptServer::set_scripting_enabled(false); // As in the editor. Scripts without `@tool` get placeholders.

	const String script_path = TestUtils::get_temp_path("old_array.gd");
	const String derived_path = TestUtils::get_temp_path("old_array_derived.gd");
	Ref<FileAccess> file = FileAccess::open(script_path, FileAccess::WRITE);
	REQUIRE(file.is_valid());
	file->store_string("extends Node\n@export var arr: PackedStringArray = []\n@export var none: PackedStringArray\n@export var any: Variant = [\"d\"]\n");
	file = FileAccess::open(derived_path, FileAccess::WRITE);
	REQUIRE(file.is_valid());
	file->store_string(vformat("extends \"%s\"\n", script_path));
	file.unref();

	for (const String &path : { script_path, derived_path }) {
		CAPTURE(path);
		const String base_path = path.get_basename() + "_base.tscn";
		file = FileAccess::open(base_path, FileAccess::WRITE);
		REQUIRE(file.is_valid());
		file->store_string(vformat("[gd_scene format=3]\n\n[ext_resource type=\"Script\" path=\"%s\" id=\"1\"]\n\n[node name=\"N\" type=\"Node\"]\nscript = ExtResource(\"1\")\narr = [\"v\"]\nnone = [\"v\"]\nany = [\"v\"]\n", path));
		file.unref();

		Ref<PackedScene> scene = ResourceLoader::load(base_path, "PackedScene");
		REQUIRE(scene.is_valid());

		// Each level inherits the scene of the level before.
		for (int level = 1; level <= 3; level++) {
			CAPTURE(level);
			Node *inherited = scene->instantiate(PackedScene::GEN_EDIT_STATE_MAIN_INHERITED);
			REQUIRE(inherited);
			inherited->set_scene_inherited_state(scene->get_state());
			inherited->set_scene_file_path(String());
			REQUIRE(inherited->get_script_instance());
			CHECK(inherited->get_script_instance()->is_placeholder());
			CHECK_EQ(inherited->get("arr"), Variant(PackedStringArray({ "v" })));
			CHECK_EQ(get_stored_properties(inherited, 0), "");

			Node *root = memnew(Node);
			root->set_name("Root");
			Node *instance = scene->instantiate(PackedScene::GEN_EDIT_STATE_INSTANCE);
			instance->set_scene_file_path(scene->get_path());
			root->add_child(instance);
			instance->set_owner(root);
			CHECK_EQ(get_stored_properties(root, 1), "");

			// The same value as in the base is no override. Another value is, also if it is the default of the script.
			instance->set("arr", PackedStringArray({ "v" }));
			CHECK_EQ(get_stored_properties(root, 1), "");
			instance->set("arr", PackedStringArray({ "w" }));
			CHECK_EQ(get_stored_properties(root, 1), "arr=PackedStringArray(\"w\");");
			instance->set("arr", PackedStringArray());
			CHECK_EQ(get_stored_properties(root, 1), "arr=PackedStringArray();");
			memdelete(root);

			Ref<PackedScene> next = memnew(PackedScene);
			CHECK_EQ(next->pack(inherited), OK);
			memdelete(inherited);
			const String next_path = path.get_basename() + vformat("_level%d.tscn", level);
			CHECK_EQ(ResourceSaver::save(next, next_path), OK);
			scene = ResourceLoader::load(next_path, "PackedScene");
			REQUIRE(scene.is_valid());
		}
	}

	ScriptServer::set_scripting_enabled(scripting_enabled);
}
#endif // TOOLS_ENABLED

TEST_CASE("[Modules][GDScript] Loading keeps ResourceCache and GDScriptCache in sync") {
	GDScriptLanguage::get_singleton()->init();
	const String path = TestUtils::get_temp_path("gdscript_load_test.gd");

	{
		Ref<FileAccess> fa = FileAccess::open(path, FileAccess::ModeFlags::WRITE);
		fa->store_string("extends Node\n");
		fa->close();
	}

	CHECK(!ResourceCache::has(path));
	CHECK(!TestGDScriptCacheAccessor::has_shallow(path));
	CHECK(!TestGDScriptCacheAccessor::has_full(path));

	Ref<GDScript> loaded = ResourceLoader::load(path);

	CHECK(ResourceCache::has(path));
	CHECK(!TestGDScriptCacheAccessor::has_shallow(path));
	CHECK(TestGDScriptCacheAccessor::has_full(path));
}

TEST_CASE("[Modules][GDScript] Validate built-in API") {
	GDScriptLanguage *lang = GDScriptLanguage::get_singleton();

	// Validate methods.
	List<MethodInfo> builtin_methods;
	lang->get_public_functions(&builtin_methods);

	SUBCASE("[Modules][GDScript] Validate built-in methods") {
		for (const MethodInfo &mi : builtin_methods) {
			for (int64_t i = 0; i < mi.arguments.size(); ++i) {
				TEST_COND((mi.arguments[i].name.is_empty() || mi.arguments[i].name.begins_with("_unnamed_arg")),
						vformat("Unnamed argument in position %d of built-in method '%s'.", i, mi.name));
			}
		}
	}

	// Validate annotations.
	List<MethodInfo> builtin_annotations;
	lang->get_public_annotations(&builtin_annotations);

	SUBCASE("[Modules][GDScript] Validate built-in annotations") {
		for (const MethodInfo &ai : builtin_annotations) {
			for (int64_t i = 0; i < ai.arguments.size(); ++i) {
				TEST_COND((ai.arguments[i].name.is_empty() || ai.arguments[i].name.begins_with("_unnamed_arg")),
						vformat("Unnamed argument in position %d of built-in annotation '%s'.", i, ai.name));
			}
		}
	}
}

static void check_single_multiline_string_error(const String &p_string, int p_start_line, int p_start_column, int p_end_line, int p_end_column, const String &p_message) {
	const String source = String("var s = \"\"\"\n") + p_string + "\n\"\"\"\n";

	GDScriptParser parser;
	parser.parse(source, "", false);
	const List<GDScriptParser::ParserError> &errors = parser.get_errors();

	REQUIRE_MESSAGE(errors.size() == 1, vformat("Expected exactly one error, got %d.", errors.size()));

	const GDScriptParser::ParserError &error = errors.front()->get();

	CHECK(error.start_line == p_start_line);
	CHECK(error.start_column == p_start_column);
	CHECK(error.end_line == p_end_line);
	CHECK(error.end_column == p_end_column);
	CHECK(error.message == p_message);
}

// These can't be part of the regular parser tests because they cannot test the position information of errors.
TEST_CASE("[Modules][GDScript] Validate multi-line string error positions") {
	check_single_multiline_string_error(String::chr(0x200E), 2, 1, 2, 2, "Invisible text direction control character present in the string, escape it (\"\\u200e\") to avoid confusion.");
	check_single_multiline_string_error("\\Uzzzzzz", 2, 3, 2, 4, "Invalid hexadecimal digit in unicode escape sequence.");
	check_single_multiline_string_error("\\p", 2, 1, 2, 3, "Invalid escape in string.");
	check_single_multiline_string_error("abc\ndef\nghi\\p", 4, 4, 4, 6, "Invalid escape in string.");
	check_single_multiline_string_error("\\uD800\\uD800", 2, 11, 2, 13, "Invalid UTF-16 sequence in string, unpaired lead surrogate.");
	check_single_multiline_string_error("\\uDC00", 2, 5, 2, 7, "Invalid UTF-16 sequence in string, unpaired trail surrogate.");
	check_single_multiline_string_error("\\uD800\\u0041", 2, 5, 2, 7, "Invalid UTF-16 sequence in string, unpaired lead surrogate.");
	check_single_multiline_string_error("\\uD800\"abc", 2, 5, 2, 7, "Invalid UTF-16 sequence in string, unpaired lead surrogate");
	check_single_multiline_string_error("\\uD800x", 2, 5, 2, 7, "Invalid UTF-16 sequence in string, unpaired lead surrogate");
	check_single_multiline_string_error("\\uD800\\\n\\u0041", 2, 5, 2, 7, "Invalid UTF-16 sequence in string, unpaired lead surrogate.");
	check_single_multiline_string_error("\\uD800\\", 2, 5, 2, 7, "Invalid UTF-16 sequence in string, unpaired lead surrogate");
	check_single_multiline_string_error("\\uD800\\\nx", 2, 5, 2, 7, "Invalid UTF-16 sequence in string, unpaired lead surrogate");
}

} // namespace GDScriptTests
