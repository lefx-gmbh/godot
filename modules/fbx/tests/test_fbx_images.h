/**************************************************************************/
/*  test_fbx_images.h                                                     */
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

#include "core/object/class_db.h"
#include "tests/test_macros.h"

#include "modules/gltf/gltf_document.h"

namespace TestFBX {

TEST_CASE("[SceneTree][FBX] External images are found in subfolders and missing ones only print a warning") {
	int messages[4] = {}; // Count per ErrorHandlerType.
	ErrorHandlerList error_handler;
	error_handler.userdata = messages;
	error_handler.errfunc = [](void *p_messages, const char *, const char *, int, const char *, const char *, bool, ErrorHandlerType p_type) {
		static_cast<int *>(p_messages)[p_type]++;
	};

	// Through ClassDB: fbx_document.h needs ufbx.h on the include path, which tests do not have.
	Ref<GLTFDocument> fbx = Object::cast_to<GLTFDocument>(ClassDB::instantiate("FBXDocument"));
	Ref<GLTFState> state = Object::cast_to<GLTFState>(ClassDB::instantiate("FBXState"));
	REQUIRE(fbx.is_valid());
	REQUIRE(state.is_valid());

	// The file names missing.png and icon.png, which is in the images folder of the base path.
	ERR_PRINT_OFF;
	add_error_handler(&error_handler);
	const Error err = fbx->append_from_file("modules/fbx/tests/data/external_images.fbx", state, 0, "tests/data");
	remove_error_handler(&error_handler);
	ERR_PRINT_ON;

	REQUIRE(err == OK);
	// The document already created the scene nodes. This hands them over, so they can be freed.
	memdelete(fbx->generate_scene(state));

	const Vector<Ref<Texture2D>> images = state->get_images();
	REQUIRE(images.size() == 2);
	CHECK(images[0].is_null());
	CHECK(images[1].is_valid());
	CHECK(messages[ERR_HANDLER_ERROR] == 0);
	CHECK(messages[ERR_HANDLER_WARNING] == 1);
}

} // namespace TestFBX
