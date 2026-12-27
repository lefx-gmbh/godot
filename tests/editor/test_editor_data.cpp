/**************************************************************************/
/*  test_editor_data.cpp                                                  */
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

TEST_FORCE_LINK(test_editor_data)

#ifdef TOOLS_ENABLED

#include "core/io/file_access.h"
#include "core/io/resource_loader.h"
#include "core/io/resource_saver.h"
#include "editor/editor_data.h"
#include "scene/2d/node_2d.h"
#include "scene/resources/packed_scene.h"
#include "tests/editor/test_scene_inheritance_fixtures.h"
#include "tests/test_utils.h"

namespace TestEditorData {

using namespace TestSceneInheritance;

// The editor must reload an open scene when a scene it is built on changes on disk.
// That scene need not be the direct base. It can sit any number of steps up a chain of
// inherited scenes. A base above the first step has no node of its own in the open
// tree.

// The short chains are part of test_editor_repeat_save.cpp. Comparing the two ends of
// a chain is enough for those. A longer chain is needed to show that the walk really
// checks every step, so the scene that changes here is not at an end.
TEST_CASE("[EditorData][Editor] A change is found in the middle of a longer chain") {
	Vector<Ref<PackedScene>> levels = { make_base(TestUtils::get_temp_path("ed_f_level_0.tscn")) };
	for (int level = 1; level < 4; level++) {
		Node *node = make_inherited(levels[level - 1]);
		node->set_name("Level" + itos(level));
		levels.push_back(save_and_load(node, TestUtils::get_temp_path("ed_f_level_" + itos(level) + ".tscn")));
		memdelete(node);
	}

	Node *outer = make_inherited(levels[3]);
	outer->set_name("Outer");
	Ref<PackedScene> outer_ps = save_and_load(outer, TestUtils::get_temp_path("ed_f_outer.tscn"));
	memdelete(outer);

	EditorData editor_data;
	const int idx = open_scene(editor_data, outer_ps);
	edit_and_save_checked(levels[1], BASE_AFTER);

	INFO("The changed scene is neither the direct base of the open scene nor the first scene of the chain.");
	CHECK(TestEditorDataInternalsAccessor::find_updated_instances(editor_data, editor_data.get_edited_scene_root(idx)));

	editor_data.clear_edited_scenes();
}

// The same pass handles inheriting and instancing in different parts. An instanced
// scene puts a node in the tree, and the walk over children finds it. An inherited
// scene puts no node there. The walk reaches it by climbing base states. Alternating
// them checks that a chain can change from one to the other at every step.
TEST_CASE("[EditorData][Editor] A change is found through mixed inheriting and instancing") {
	Ref<PackedScene> base_ps = make_base(TestUtils::get_temp_path("ed_g_base.tscn"));

	Node *first = make_inherited(base_ps);
	first->set_name("First");
	Ref<PackedScene> first_ps = save_and_load(first, TestUtils::get_temp_path("ed_g_first.tscn"));
	memdelete(first);

	Node *second = memnew(Node);
	second->set_name("Second");
	Node *first_instance = make_instance(first_ps);
	second->add_child(first_instance);
	first_instance->set_owner(second);
	Ref<PackedScene> second_ps = save_and_load(second, TestUtils::get_temp_path("ed_g_second.tscn"));
	memdelete(second);

	Node *third = make_inherited(second_ps);
	third->set_name("Third");
	Ref<PackedScene> third_ps = save_and_load(third, TestUtils::get_temp_path("ed_g_third.tscn"));
	memdelete(third);

	Node *outer = memnew(Node);
	outer->set_name("Outer");
	Node *third_instance = make_instance(third_ps);
	outer->add_child(third_instance);
	third_instance->set_owner(outer);
	Ref<PackedScene> outer_ps = save_and_load(outer, TestUtils::get_temp_path("ed_g_outer.tscn"));
	memdelete(outer);

	EditorData editor_data;
	const int idx = open_scene(editor_data, outer_ps);
	edit_and_save_checked(base_ps, BASE_AFTER);

	INFO("The base is reached by inheriting, instancing, inheriting and instancing again.");
	CHECK(TestEditorDataInternalsAccessor::find_updated_instances(editor_data, editor_data.get_edited_scene_root(idx)));

	editor_data.clear_edited_scenes();
}

// Two branches of one tree can hold different snapshots of the same base scene, one
// from before a save and one from after. The walk therefore cannot note a base as done
// by its path. The branch that noted it says nothing about the state the other branch
// holds.
TEST_CASE("[EditorData][Editor] A stale branch is found although a current branch shares its base") {
	const String base_path = TestUtils::get_temp_path("ed_p_base.tscn");
	Ref<PackedScene> base_ps = make_base(base_path);

	Node *left = make_inherited(base_ps);
	left->set_name("Left");
	Ref<PackedScene> left_ps = save_and_load(left, TestUtils::get_temp_path("ed_p_left.tscn"));
	memdelete(left);

	Node *right = make_inherited(base_ps);
	right->set_name("Right");
	Ref<PackedScene> right_ps = save_and_load(right, TestUtils::get_temp_path("ed_p_right.tscn"));
	memdelete(right);

	// The left branch is built while the base still says what it said at load time, which
	// is what makes it stale rather than merely bookkept as stale. Building both branches
	// after the save, as instantiating the whole outer scene from disk would, gives two
	// branches that are equally current and leaves nothing for the walk to find.
	Node *left_instance = make_instance(left_ps);
	left_instance->set_name("LeftInstance");

	edit_and_save_checked(base_ps, BASE_AFTER);

	// What the editor's filesystem scan does when it notices the file changed.
	Ref<PackedScene> reloaded = ResourceLoader::load(base_path, "PackedScene", ResourceFormatLoader::CACHE_MODE_REPLACE);

	// The right branch is built afterwards, so it picks the base up as it now stands.
	Node *right_instance = make_instance(right_ps);
	right_instance->set_name("RightInstance");

	// The scenario only means something if the two branches really do hold separate
	// states of the one base. The later one must be current and the earlier one stale.
	const uint64_t file_time = FileAccess::get_modified_time(base_path);
	Ref<SceneState> left_base = left_instance->get_scene_instance_state()->get_base_scene_state();
	Ref<SceneState> right_base = right_instance->get_scene_instance_state()->get_base_scene_state();
	REQUIRE(left_base.is_valid());
	REQUIRE(right_base.is_valid());
	REQUIRE_MESSAGE(left_base != right_base, "Both branches ended up on one state, so nothing is being tested.");
	REQUIRE_MESSAGE(right_base->get_last_modified_time() == file_time, "The branch checked first is not current, so it would report the change itself.");
	REQUIRE_MESSAGE(left_base->get_last_modified_time() != file_time, "The other branch is not stale, so there is nothing to miss.");

	// The tree is assembled from the branches already built rather than instantiated from
	// a file, because the order the two branches were built in is the point of the test.
	// The current branch is added first, so it is the one that passes and notes the path.
	Node *outer = memnew(Node);
	outer->set_name("Outer");
	outer->add_child(right_instance);
	right_instance->set_owner(outer);
	outer->add_child(left_instance);
	left_instance->set_owner(outer);

	EditorData editor_data;
	const int idx = editor_data.add_edited_scene(-1);
	editor_data.set_edited_scene(idx);
	editor_data.set_edited_scene_root(outer);

	INFO("The second branch still holds the base as it was before the save.");
	CHECK(TestEditorDataInternalsAccessor::find_updated_instances(editor_data, editor_data.get_edited_scene_root(idx)));

	editor_data.clear_edited_scenes();
}

TEST_CASE("[EditorData][Editor] An unchanged base scene leaves the open scene alone") {
	Ref<PackedScene> base_ps = make_base(TestUtils::get_temp_path("ed_e_base.tscn"));

	Node *middle = make_inherited(base_ps);
	middle->set_name("Middle");
	Ref<PackedScene> middle_ps = save_and_load(middle, TestUtils::get_temp_path("ed_e_middle.tscn"));
	memdelete(middle);

	Node *outer = make_inherited(middle_ps);
	outer->set_name("Outer");
	Ref<PackedScene> outer_ps = save_and_load(outer, TestUtils::get_temp_path("ed_e_outer.tscn"));
	memdelete(outer);

	EditorData editor_data;
	const int idx = open_scene(editor_data, outer_ps);

	INFO("Nothing was saved, so walking the chain must not ask for a reload.");
	CHECK_FALSE(TestEditorDataInternalsAccessor::find_updated_instances(editor_data, editor_data.get_edited_scene_root(idx)));

	editor_data.clear_edited_scenes();
}

} // namespace TestEditorData

#endif // TOOLS_ENABLED
