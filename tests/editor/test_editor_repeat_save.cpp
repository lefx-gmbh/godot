/**************************************************************************/
/*  test_editor_repeat_save.cpp                                           */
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

TEST_FORCE_LINK(test_editor_repeat_save)

#ifdef TOOLS_ENABLED

#include "editor/editor_data.h"
#include "scene/2d/node_2d.h"
#include "scene/resources/packed_scene.h"
#include "tests/editor/test_scene_inheritance_fixtures.h"
#include "tests/test_utils.h"

// The base scene is edited and saved repeatedly while a derived scene sits open in an
// editor tab. The first check is that the editor notices the save. test_editor_data.cpp
// stops there, for more scene shapes. This one carries on through the reload itself,
// because that is where the damage happens.
//
// Two things have to be checked, and only one of them is visible to a user at a glance:
//
//   1. The reloaded node still shows the current base value.
//   2. The reloaded scene does not STORE that value as an override of its own.
//
// The second is the real defect. Once the scene stores its own `position`, it has
// stopped following the base, and the next base save leaves it stale. A single round
// cannot tell the two apart -- after one save the stored override and the base value
// are both 200 and look identical -- so the shapes with a chained base, which broke
// from round 2, are driven through three rounds, 100 -> 200 -> 300 -> 400. The third round
// shows that a state cached in round 2 is refreshed. The stored-override check is what
// makes even round 1 meaningful. Each round costs up to a second, because the file
// modification time has to move.
//
// The reload performed below is EditorData::reload_scene_from_memory (editor_data.cpp)
// minus its one editor-only line. That function packs the live root, instantiates the
// pack as a main scene, and hands the result to EditorNode::set_edited_scene. Only that
// last call needs a running editor; the pack-and-instantiate pair IS the reload, so it
// is done here directly and the result registered through EditorData::set_edited_scene_root.
// Its intermediate PackedScene is also exactly what a subsequent "Save Scene" would
// write to disk, which is why the override check reads that state rather than the file.

namespace TestEditorRepeatSave {

using namespace TestSceneInheritance;

// The value the base starts at, then one save per further entry.
static const Vector2 ROUND_POSITIONS[] = {
	Vector2(100, 0),
	Vector2(200, 0),
	Vector2(300, 0),
	Vector2(400, 0),
};

static Ref<PackedScene> save_inherited(const Ref<PackedScene> &p_base, const String &p_name, const String &p_file) {
	Node *root = make_inherited(p_base);
	root->set_name(p_name);
	Ref<PackedScene> packed = save_and_load(root, TestUtils::get_temp_path(p_file));
	memdelete(root);
	return packed;
}

static Ref<PackedScene> save_with_instance(const Ref<PackedScene> &p_scene, const String &p_name, const String &p_file) {
	Node *root = memnew(Node);
	root->set_name(p_name);
	Node *instance = make_instance(p_scene);
	root->add_child(instance);
	instance->set_owner(root);
	Ref<PackedScene> packed = save_and_load(root, TestUtils::get_temp_path(p_file));
	memdelete(root);
	return packed;
}

// EditorData::reload_scene_from_memory without its EditorNode line. r_packed keeps the
// pack alive because it is the artifact the assertions read: what "Save Scene" would put
// on disk right now.
static Node *reload_edited_scene(EditorData &p_editor_data, int p_idx, Ref<PackedScene> &r_packed) {
	Node *old_root = p_editor_data.get_edited_scene_root(p_idx);

	r_packed.instantiate();
	// Pack first, so it stores diffs to the previous version of the saved scene.
	REQUIRE(r_packed->pack(old_root) == OK);
	Node *new_scene = r_packed->instantiate(PackedScene::GEN_EDIT_STATE_MAIN);
	REQUIRE(new_scene != nullptr);

	new_scene->set_scene_file_path(old_root->get_scene_file_path());
	p_editor_data.set_edited_scene_root(new_scene);
	memdelete(old_root);
	return new_scene;
}

// Outer never overrides `position` anywhere -- no round of this test ever touches a node
// in the outer scene. So any stored `position` in its state is the scene having quietly
// detached from the base, which is the Inspector's revert arrow seen by hand.
static void check_no_stored_position(const Ref<PackedScene> &p_packed, const String &p_shape, int p_round) {
	Ref<SceneState> state = p_packed->get_state();
	REQUIRE(state.is_valid());

	for (int i = 0; i < state->get_node_count(); i++) {
		for (int p = 0; p < state->get_node_property_count(i); p++) {
			if (state->get_node_property_name(i, p) != StringName("position")) {
				continue;
			}
			CHECK_MESSAGE(false, vformat("shape %s, round %d: node '%s' stores its own position = %s", p_shape, p_round, state->get_node_path(i), state->get_node_property_value(i, p)));
		}
	}
}

// Opens p_outer_ps and saves the base p_rounds times. p_follower is the node inside
// outer that is supposed to keep following the base.
static void run_rounds(const Ref<PackedScene> &p_base_ps, const Ref<PackedScene> &p_outer_ps,
		const NodePath &p_follower, const String &p_shape, int p_rounds) {
	EditorData editor_data;
	const int idx = open_scene(editor_data, p_outer_ps);

	for (int round = 1; round <= p_rounds; round++) {
		edit_and_save_checked(p_base_ps, ROUND_POSITIONS[round]);

		Node *root = editor_data.get_edited_scene_root(idx);
		REQUIRE(root != nullptr);

		INFO("shape ", p_shape, ", round ", round);
		CHECK_MESSAGE(TestEditorDataInternalsAccessor::find_updated_instances(editor_data, root),
				vformat("shape %s, round %d: the editor would not even notice the base save", p_shape, round));

		Ref<PackedScene> packed;
		root = reload_edited_scene(editor_data, idx, packed);

		// The override check comes first: it is the defect, and it is true even in the
		// round where the displayed value happens to agree with the base.
		check_no_stored_position(packed, p_shape, round);

		Node2D *follower = Object::cast_to<Node2D>(root->get_node_or_null(p_follower));
		REQUIRE(follower != nullptr);
		CHECK_MESSAGE(follower->get_position() == ROUND_POSITIONS[round],
				vformat("shape %s, round %d: follower shows %s, base is %s",
						p_shape, round, String(follower->get_position()),
						String(ROUND_POSITIONS[round])));
	}

	editor_data.clear_edited_scenes();
}

TEST_CASE("[EditorData][Editor] Repeated base scene saves keep derived scenes following the base") {
	// Shapes a and c never broke. They are the control, so one round is enough.
	SUBCASE("a: outer inherits base") {
		Ref<PackedScene> base_ps = make_base(TestUtils::get_temp_path("rs_a_base.tscn"), ROUND_POSITIONS[0]);
		Ref<PackedScene> outer_ps = save_inherited(base_ps, "Outer", "rs_a_outer.tscn");
		run_rounds(base_ps, outer_ps, NodePath("."), "a", 1);
	}

	SUBCASE("b: outer instances a scene that inherits base") {
		Ref<PackedScene> base_ps = make_base(TestUtils::get_temp_path("rs_b_base.tscn"), ROUND_POSITIONS[0]);
		Ref<PackedScene> middle_ps = save_inherited(base_ps, "Middle", "rs_b_middle.tscn");
		Ref<PackedScene> outer_ps = save_with_instance(middle_ps, "Outer", "rs_b_outer.tscn");
		run_rounds(base_ps, outer_ps, NodePath("Middle"), "b", 3);
	}

	SUBCASE("c: outer instances a scene that instances base") {
		Ref<PackedScene> base_ps = make_base(TestUtils::get_temp_path("rs_c_base.tscn"), ROUND_POSITIONS[0]);
		Ref<PackedScene> middle_ps = save_with_instance(base_ps, "Middle", "rs_c_middle.tscn");
		Ref<PackedScene> outer_ps = save_with_instance(middle_ps, "Outer", "rs_c_outer.tscn");
		run_rounds(base_ps, outer_ps, NodePath("Middle/Base"), "c", 1);
	}

	SUBCASE("d: outer inherits a scene that inherits base") {
		Ref<PackedScene> base_ps = make_base(TestUtils::get_temp_path("rs_d_base.tscn"), ROUND_POSITIONS[0]);
		Ref<PackedScene> middle_ps = save_inherited(base_ps, "Middle", "rs_d_middle.tscn");
		Ref<PackedScene> outer_ps = save_inherited(middle_ps, "Outer", "rs_d_outer.tscn");
		run_rounds(base_ps, outer_ps, NodePath("."), "d", 3);
	}
}

} // namespace TestEditorRepeatSave

#endif // TOOLS_ENABLED
