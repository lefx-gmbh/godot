/**************************************************************************/
/*  test_node_3d.cpp                                                      */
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

#include "tests/test_macros.h"

TEST_FORCE_LINK(test_node_3d)

#ifndef _3D_DISABLED

#include "core/io/resource_loader.h"
#include "core/io/resource_saver.h"
#include "scene/3d/node_3d.h"
#include "scene/resources/packed_scene.h"
#include "tests/test_utils.h"

namespace TestNode3D {

// Saves a node to a text scene and loads it again. The scene file stores
// `transform` before `rotation_order`, so the load sets them in that order.
static Node3D *save_and_load(EulerOrder p_order, const Transform3D &p_transform) {
	Node3D *node = memnew(Node3D);
	node->set_rotation_order(p_order);
	node->set_transform(p_transform);
	Ref<PackedScene> packed;
	packed.instantiate();
	packed->pack(node);
	memdelete(node);

	const String path = TestUtils::get_temp_path("node_3d_rotation_order_" + itos(int(p_order)) + ".tscn");
	REQUIRE(ResourceSaver::save(packed, path) == OK);
	Ref<PackedScene> loaded = ResourceLoader::load(path, "PackedScene", ResourceFormatLoader::CACHE_MODE_IGNORE);
	REQUIRE(loaded.is_valid());
	return Object::cast_to<Node3D>(loaded->instantiate());
}

TEST_CASE("[Node3D] Rotation order set after the transform") {
	const Basis rotation_basis = Basis::from_euler(Vector3(0.4, -0.7, 1.1), EulerOrder::XYZ);
	const Vector3 scale(1.5, 0.5, 2);
	const Basis basis = rotation_basis * Basis::from_scale(scale);
	const Transform3D transform(basis, Vector3(1, 2, 3));
	const EulerOrder orders[] = { EulerOrder::XYZ, EulerOrder::XZY, EulerOrder::YXZ, EulerOrder::YZX, EulerOrder::ZXY, EulerOrder::ZYX };

	for (EulerOrder order : orders) {
		INFO("Rotation order: ", int(order));
		const Vector3 expected = basis.get_euler_normalized(order);

		// After a load, the rotation describes the basis in the node's order.
		Node3D *loaded = save_and_load(order, transform);
		REQUIRE(loaded != nullptr);
		CHECK(loaded->get_rotation_order() == order);
		CHECK(loaded->get_basis().is_equal_approx(basis));
		const Vector3 rotation = loaded->get_rotation();
		CHECK_MESSAGE(rotation.is_equal_approx(expected), vformat("%s != %s", rotation, expected));
		CHECK(loaded->get_scale().is_equal_approx(scale));

		// An edit of one rotation component keeps the other two and the scale.
		const Vector3 edit(0.2, 0, 0);
		loaded->set_rotation(rotation + edit);
		CHECK(loaded->get_basis().is_equal_approx(Basis::from_euler(expected + edit, order) * Basis::from_scale(scale)));
		memdelete(loaded);

		// A scale change keeps the rotation.
		Node3D *node = memnew(Node3D);
		node->set_transform(transform);
		node->set_rotation_order(order);
		node->set_scale(Vector3(2, 2, 2));
		CHECK(node->get_basis().is_equal_approx(rotation_basis * Basis::from_scale(Vector3(2, 2, 2))));
		memdelete(node);
	}
}

} // namespace TestNode3D

#endif // _3D_DISABLED
