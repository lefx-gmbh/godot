/**************************************************************************/
/*  test_resource_importer_scene.cpp                                      */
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

TEST_FORCE_LINK(test_resource_importer_scene)

#ifdef TOOLS_ENABLED

#include "editor/import/3d/resource_importer_scene.h"
#include "scene/2d/node_2d.h"
#include "scene/3d/node_3d.h"
#include "scene/animation/animation_player.h"
#include "scene/resources/audio/audio_stream_wav.h"

// Internal to resource_importer_scene.cpp. The scene importer applies nodes/root_scale with it.
void _apply_permanent_scale_to_descendants(Node *p_root_node, Vector3 p_scale);

namespace TestResourceImporterScene {

constexpr double TOL = 1e-5;

// Godot builds the tests without exceptions, so a failed REQUIRE does not stop the test. Checks
// that later code depends on use this and return.
static bool expect(bool p_condition, const String &p_message) {
	CHECK_MESSAGE(p_condition, p_message);
	return p_condition;
}

// One slice in the 8-element form that ResourceImporterScene::_post_fix_animations builds.
static void push_slice(Array &r_slices, const String &p_name, float p_from, float p_to, bool p_reaches_end) {
	r_slices.push_back(p_name);
	r_slices.push_back(p_from);
	r_slices.push_back(p_to);
	r_slices.push_back(Animation::LOOP_NONE);
	r_slices.push_back(false);
	r_slices.push_back(String());
	r_slices.push_back(false);
	r_slices.push_back(p_reaches_end);
}

struct Cut {
	const char *name;
	int from_frame;
	int end_frame;
};

// Slice ends from frames, as the importer computes them.
static Array cuts_to_slices(const Vector<Cut> &p_cuts, float p_fps, double p_length) {
	Array slices;
	for (const Cut &cut : p_cuts) {
		push_slice(slices, cut.name, cut.from_frame / p_fps, cut.end_frame / p_fps, ResourceImporterScene::_slice_reaches_source_end(cut.end_frame, p_fps, p_length));
	}
	return slices;
}

// Runs the importer's slicer on p_source and returns the slices in the order of p_slices.
static Vector<Ref<Animation>> run_slices(const Ref<Animation> &p_source, const Array &p_slices) {
	AnimationPlayer *player = memnew(AnimationPlayer);
	Ref<AnimationLibrary> library;
	library.instantiate();
	library->add_animation("Take", p_source);
	player->add_animation_library(StringName(), library);
	Ref<ResourceImporterScene> scene_importer;
	scene_importer.instantiate();
	LocalVector<Pair<Ref<Animation>, String>> saves;
	scene_importer->_create_slices(player, p_source, p_slices, true, saves);
	Vector<Ref<Animation>> parts;
	for (int i = 0; i < p_slices.size(); i += 8) {
		const StringName name = p_slices[i];
		parts.push_back(player->has_animation(name) ? player->get_animation(name) : Ref<Animation>());
	}
	memdelete(player);
	return parts;
}

// A method track "Cube" and an animation track "AnimationPlayer" with one key at each time.
static Ref<Animation> make_event_source(double p_length, const Vector<double> &p_times) {
	Ref<Animation> source;
	source.instantiate();
	source->set_length(p_length);
	const int method = source->add_track(Animation::TYPE_METHOD);
	source->track_set_path(method, NodePath("Cube"));
	const int clip = source->add_track(Animation::TYPE_ANIMATION);
	source->track_set_path(clip, NodePath("AnimationPlayer"));
	for (double t : p_times) {
		const bool stop = Math::is_equal_approx(t, 1.5);
		Dictionary call;
		call["method"] = "m";
		Array args;
		args.push_back(t);
		call["args"] = args;
		source->track_insert_key(method, t, call, stop ? 0.5 : 1.0);
		source->animation_track_insert_key(clip, t, stop ? StringName("[stop]") : StringName(vformat("c%.1f", t)));
	}
	return source;
}

// 8-bit mono, 1000 Hz, 300 bytes: 0.3 s.
static Ref<AudioStreamWAV> make_stream(AudioStreamWAV::LoopMode p_loop_mode) {
	Ref<AudioStreamWAV> stream;
	stream.instantiate();
	stream->set_format(AudioStreamWAV::FORMAT_8_BITS);
	stream->set_mix_rate(1000);
	stream->set_stereo(false);
	Vector<uint8_t> data;
	data.resize(300);
	data.fill(128);
	stream->set_data(data);
	stream->set_loop_mode(p_loop_mode);
	stream->set_loop_begin(0);
	stream->set_loop_end(300);
	return stream;
}

struct AudioKey {
	double time;
	double start;
	double end;
};

// A stream with a set length and has_loop(), without WAV data or WAV loop mode. The slicer only asks
// it for both; it is never played.
class FixedStream : public AudioStream {
public:
	double length = 0.0;
	bool loop = false;

	virtual double get_length() const override { return length; }
	virtual bool has_loop() const override { return loop; }
};

static Ref<FixedStream> make_fixed_stream(double p_length, bool p_loop) {
	Ref<FixedStream> stream;
	stream.instantiate();
	stream->length = p_length;
	stream->loop = p_loop;
	return stream;
}

// The T1 source "Take" (plan section 5).
static Ref<Animation> make_take(const Ref<AudioStreamWAV> &p_sound, const Ref<AudioStreamWAV> &p_loop, bool p_disabled) {
	Ref<Animation> source = make_event_source(2.0, { 0.1, 0.5, 0.9, 1.0, 1.1, 1.5, 2.0 });
	const int audio = source->add_track(Animation::TYPE_AUDIO);
	source->track_set_path(audio, NodePath("Audio"));
	source->audio_track_set_use_blend(audio, false);
	const AudioKey sounds[] = { { 0.1, 0.0, 0.0 }, { 0.5, 0.05, 0.0 }, { 0.9, 0.0, 0.0 }, { 1.5, 0.0, 0.1 } };
	for (const AudioKey &key : sounds) {
		source->audio_track_insert_key(audio, key.time, p_sound, key.start, key.end);
	}
	const int loop = source->add_track(Animation::TYPE_AUDIO);
	source->track_set_path(loop, NodePath("AudioLoop"));
	source->audio_track_insert_key(loop, 0.1, p_loop);
	const int value = source->add_track(Animation::TYPE_VALUE);
	source->track_set_path(value, NodePath("Cube:visible"));
	source->value_track_set_update_mode(value, Animation::UPDATE_DISCRETE);
	const double value_times[] = { 0.1, 0.5, 0.9, 1.1, 1.5, 1.9 };
	for (int i = 0; i < 6; i++) {
		source->track_insert_key(value, value_times[i], i % 2 == 0);
	}
	if (p_disabled) {
		for (int track = 0; track < 3; track++) { // Cube method, AnimationPlayer, Audio.
			source->track_set_enabled(track, false);
		}
	}
	return source;
}

// Checks a method or animation track of a slice. p_source_times lists the source keys the slice must
// hold. A key the float partition puts at or after the slice end must sit exactly at the slice length.
static void check_events(const Ref<Animation> &p_source, const Ref<Animation> &p_part, const NodePath &p_path, Animation::TrackType p_type, float p_from, float p_to, const Vector<double> &p_source_times, bool p_enabled) {
	const String where = vformat("%s %s", p_part->get_name(), String(p_path));
	const int src = p_source->find_track(p_path, p_type);
	const int dst = p_part->find_track(p_path, p_type);
	if (p_source_times.is_empty()) {
		CHECK_MESSAGE((dst < 0 || p_part->track_get_key_count(dst) == 0), String(where + ": expected no keys."));
		return;
	}
	if (!expect(dst >= 0, String(where + ": no track in the slice."))) {
		return;
	}
	CHECK_MESSAGE(p_part->track_is_enabled(dst) == p_enabled, String(where + ": wrong enabled state."));
	if (!expect(p_part->track_get_key_count(dst) == p_source_times.size(), String(where + vformat(": %d keys.", p_part->track_get_key_count(dst))))) {
		return;
	}
	for (int i = 0; i < p_source_times.size(); i++) {
		const double st = p_source_times[i];
		const int sk = p_source->track_find_key(src, st, Animation::FIND_MODE_APPROX);
		const double t = p_part->track_get_key_time(dst, i);
		if (float(st) < p_to) {
			CHECK_MESSAGE(t == doctest::Approx(st - double(p_from)), String(where + vformat(": key %d at %f.", i, t)));
		} else {
			CHECK_MESSAGE(t == p_part->get_length(), String(where + vformat(": terminal key at %.9f, length %.9f.", t, p_part->get_length())));
		}
		CHECK_MESSAGE((p_part->track_get_key_value(dst, i) == p_source->track_get_key_value(src, sk)), String(where + vformat(": key %d value.", i)));
		CHECK_MESSAGE(p_part->track_get_key_transition(dst, i) == p_source->track_get_key_transition(src, sk), String(where + vformat(": key %d transition.", i)));
	}
}

// Checks an audio track of a slice. use_blend must match the source track.
static void check_audio(const Ref<Animation> &p_source, const Ref<Animation> &p_part, const NodePath &p_path, const Ref<AudioStream> &p_stream, const Vector<AudioKey> &p_keys, bool p_enabled) {
	const String where = vformat("%s %s", p_part->get_name(), String(p_path));
	const int src = p_source->find_track(p_path, Animation::TYPE_AUDIO);
	const int dst = p_part->find_track(p_path, Animation::TYPE_AUDIO);
	if (p_keys.is_empty()) {
		CHECK_MESSAGE((dst < 0 || p_part->track_get_key_count(dst) == 0), String(where + ": expected no keys."));
		return;
	}
	if (!expect(dst >= 0, String(where + ": no track in the slice."))) {
		return;
	}
	CHECK_MESSAGE(p_part->track_is_enabled(dst) == p_enabled, String(where + ": wrong enabled state."));
	CHECK_MESSAGE(p_part->audio_track_is_use_blend(dst) == p_source->audio_track_is_use_blend(src), String(where + ": use_blend differs from the source."));
	if (!expect(p_part->track_get_key_count(dst) == p_keys.size(), String(where + vformat(": %d keys.", p_part->track_get_key_count(dst))))) {
		return;
	}
	for (int i = 0; i < p_keys.size(); i++) {
		INFO(String(where + vformat(": key %d", i)));
		CHECK(p_part->track_get_key_time(dst, i) == doctest::Approx(p_keys[i].time));
		CHECK(p_part->audio_track_get_key_start_offset(dst, i) == doctest::Approx(p_keys[i].start));
		CHECK(p_part->audio_track_get_key_end_offset(dst, i) == doctest::Approx(p_keys[i].end));
		CHECK(p_part->audio_track_get_key_stream(dst, i).ptr() == p_stream.ptr());
	}
}

static Vector<double> track_times(const Ref<Animation> &p_anim, int p_track) {
	Vector<double> times;
	for (int k = 0; k < p_anim->track_get_key_count(p_track); k++) {
		times.push_back(p_anim->track_get_key_time(p_track, k));
	}
	return times;
}

static void check_times(const Vector<double> &p_times, const Vector<double> &p_expected, const String &p_where) {
	if (!expect(p_times.size() == p_expected.size(), String(p_where + vformat(": %d keys, expected %d.", p_times.size(), p_expected.size())))) {
		return;
	}
	for (int i = 0; i < p_expected.size(); i++) {
		CHECK_MESSAGE(p_times[i] == doctest::Approx(p_expected[i]), String(p_where + vformat(": key %d at %f, expected %f.", i, p_times[i], p_expected[i])));
	}
}

struct T1Row {
	Cut cut;
	Vector<double> events; // Source times of the method and animation keys.
	Vector<AudioKey> audio;
	Vector<AudioKey> audio_loop;
};

TEST_CASE("[ResourceImporterScene][Audio] Slices keep method, audio and animation keys") {
	const Ref<AudioStreamWAV> sound = make_stream(AudioStreamWAV::LOOP_DISABLED);
	const Ref<AudioStreamWAV> looping = make_stream(AudioStreamWAV::LOOP_FORWARD);
	REQUIRE(sound->get_length() == doctest::Approx(0.3));

	// 100 fps, so that every slice end of the plan's table is a whole frame.
	const float fps = 100.0f;
	const T1Row rows[] = {
		{ { "A", 0, 100 }, { 0.1, 0.5, 0.9 }, { { 0.1, 0, 0 }, { 0.5, 0.05, 0 }, { 0.9, 0, 0 } }, { { 0.1, 0, 0 } } },
		{ { "B", 100, 200 }, { 1.0, 1.1, 1.5, 2.0 }, { { 0, 0.1, 0 }, { 0.5, 0, 0.1 } }, { { 0, 0.9, 0 } } },
		{ { "C", 30, 70 }, { 0.5 }, { { 0, 0.2, 0 }, { 0.2, 0.05, 0 } }, { { 0, 0.2, 0 } } },
		{ { "D", 42, 48 }, {}, {}, { { 0, 0.32, 0 } } },
		{ { "E", 162, 180 }, {}, { { 0, 0.12, 0.1 } }, { { 0, 1.52, 0 } } },
		{ { "F", 172, 180 }, {}, {}, { { 0, 1.62, 0 } } },
	};

	SUBCASE("method, animation and audio keys") {
		const Ref<Animation> source = make_take(sound, looping, false);
		Vector<Cut> cuts;
		for (const T1Row &row : rows) {
			cuts.push_back(row.cut);
		}
		const Vector<Ref<Animation>> parts = run_slices(source, cuts_to_slices(cuts, fps, source->get_length()));
		for (int i = 0; i < 6; i++) {
			const T1Row &row = rows[i];
			REQUIRE(parts[i].is_valid());
			const float from = row.cut.from_frame / fps;
			const float to = row.cut.end_frame / fps;
			check_events(source, parts[i], NodePath("Cube"), Animation::TYPE_METHOD, from, to, row.events, true);
			check_events(source, parts[i], NodePath("AnimationPlayer"), Animation::TYPE_ANIMATION, from, to, row.events, true);
			check_audio(source, parts[i], NodePath("Audio"), sound, row.audio, true);
			check_audio(source, parts[i], NodePath("AudioLoop"), looping, row.audio_loop, true);
		}
		// Control: value tracks behave as on stock.
		check_times(track_times(parts[0], parts[0]->find_track(NodePath("Cube:visible"), Animation::TYPE_VALUE)), { 0.1, 0.5, 0.9, 1.0 }, "A Cube:visible");
		check_times(track_times(parts[1], parts[1]->find_track(NodePath("Cube:visible"), Animation::TYPE_VALUE)), { 0, 0.1, 0.5, 0.9 }, "B Cube:visible");
	}

	SUBCASE("disabled tracks keep disabled") {
		const Ref<Animation> source = make_take(sound, looping, true);
		const Vector<Ref<Animation>> parts = run_slices(source, cuts_to_slices({ rows[0].cut, rows[1].cut }, fps, source->get_length()));
		for (int i = 0; i < 2; i++) {
			const T1Row &row = rows[i];
			REQUIRE(parts[i].is_valid());
			const float from = row.cut.from_frame / fps;
			const float to = row.cut.end_frame / fps;
			check_events(source, parts[i], NodePath("Cube"), Animation::TYPE_METHOD, from, to, row.events, false);
			check_events(source, parts[i], NodePath("AnimationPlayer"), Animation::TYPE_ANIMATION, from, to, row.events, false);
			check_audio(source, parts[i], NodePath("Audio"), sound, row.audio, false);
			check_audio(source, parts[i], NodePath("AudioLoop"), looping, row.audio_loop, true);
		}
	}

	SUBCASE("looping audio, end offset beyond the stream") {
		// len - s - d < 0: the mixer never stops this sound, so it still plays at the slice start.
		Ref<Animation> source;
		source.instantiate();
		source->set_length(2.0);
		const int loop = source->add_track(Animation::TYPE_AUDIO);
		source->track_set_path(loop, NodePath("AudioLoop"));
		source->audio_track_set_use_blend(loop, false);
		source->audio_track_insert_key(loop, 0.1, looping, 0.0, 0.4);
		const Vector<Ref<Animation>> parts = run_slices(source, cuts_to_slices({ { "late", 50, 100 } }, fps, source->get_length()));
		REQUIRE(parts[0].is_valid());
		check_audio(source, parts[0], NodePath("AudioLoop"), looping, { { 0, 0.4, 0.4 } }, true);
	}

	SUBCASE("carry rules for the sound playing at the slice start") {
		// Slice 1.0 s to 1.5 s. Each row's track also has a key at 1.2 s, which every slice must hold.
		const struct {
			const char *name;
			Ref<AudioStream> stream;
			Vector<AudioKey> earlier; // Source keys before the slice start.
			Vector<AudioKey> carried; // The carried key at 0, or none.
		} carry_rows[] = {
			// Rule 3: a stream of length 0 always plays on.
			{ "length 0", make_fixed_stream(0.0, false), { { 0.5, 0.1, 0 } }, { { 0, 0.6, 0 } } },
			// Rule 2 by has_loop() alone: as a finite stream of 0.25 s it would have ended at 0.75 s.
			{ "has_loop", make_fixed_stream(0.25, true), { { 0.5, 0, 0 } }, { { 0, 0.5, 0 } } },
			// Rule 1 wins over rule 2: len - s - d = 0.2 s.
			{ "looping trimmed ended", looping, { { 0.5, 0, 0.1 } }, {} },
			{ "looping trimmed plays", looping, { { 0.9, 0, 0.1 } }, { { 0, 0.1, 0.1 } } },
			// The key at 0.75 s has ended. The key at 0.25 s would still play but is not the last one.
			{ "older key behind an ended one", make_fixed_stream(1.0, false), { { 0.25, 0, 0 }, { 0.75, 0.9, 0 } }, {} },
			// Ends exactly at the slice start: rule 3, then rule 1.
			{ "ends at the start", make_fixed_stream(0.5, false), { { 0.5, 0, 0 } }, {} },
			{ "trimmed ends at the start", make_fixed_stream(1.0, false), { { 0.5, 0.25, 0.25 } }, {} },
			{ "ends 0.0078125 s after the start", make_fixed_stream(0.5 + 1.0 / 128.0, false), { { 0.5, 0, 0 } }, { { 0, 0.5, 0 } } },
		};
		for (const auto &row : carry_rows) {
			Ref<Animation> source;
			source.instantiate();
			source->set_length(2.0);
			const int audio = source->add_track(Animation::TYPE_AUDIO);
			source->track_set_path(audio, NodePath("Audio"));
			for (const AudioKey &key : row.earlier) {
				source->audio_track_insert_key(audio, key.time, row.stream, key.start, key.end);
			}
			source->audio_track_insert_key(audio, 1.2, row.stream);
			const Vector<Ref<Animation>> parts = run_slices(source, cuts_to_slices({ { row.name, 100, 150 } }, fps, source->get_length()));
			REQUIRE(parts[0].is_valid());
			Vector<AudioKey> expected = row.carried;
			expected.push_back({ 0.2, 0, 0 });
			check_audio(source, parts[0], NodePath("Audio"), row.stream, expected, true);
		}
	}

	SUBCASE("audio key at the source end") {
		// to = 63 / 30.0f is below the double 2.1, so only the source-end rule takes the key at 2.1 s.
		Ref<Animation> source;
		source.instantiate();
		source->set_length(2.1);
		const int audio = source->add_track(Animation::TYPE_AUDIO);
		source->track_set_path(audio, NodePath("Audio"));
		source->audio_track_insert_key(audio, 1.5, sound);
		source->audio_track_insert_key(audio, 2.1, sound, 0.05, 0);
		const Vector<Ref<Animation>> parts = run_slices(source, cuts_to_slices({ { "end", 30, 63 } }, 30.0f, 2.1));
		REQUIRE(parts[0].is_valid());
		check_audio(source, parts[0], NodePath("Audio"), sound, { { 0.5, 0, 0 }, { parts[0]->get_length(), 0.05, 0 } }, true);
	}
}

TEST_CASE("[ResourceImporterScene] Slices keep event keys at the source end") {
	SUBCASE("source end on a frame") {
		// to = 63 / 30.0f = 2.0999999046 and (float)2.1 is the same float, so kt < to fails.
		const Ref<Animation> source = make_event_source(2.1, { 1.5, 2.1 });
		const Vector<Ref<Animation>> parts = run_slices(source, cuts_to_slices({ { "end", 30, 63 } }, 30.0f, 2.1));
		REQUIRE(parts[0].is_valid());
		check_events(source, parts[0], NodePath("Cube"), Animation::TYPE_METHOD, 30 / 30.0f, 63 / 30.0f, { 1.5, 2.1 }, true);
		check_events(source, parts[0], NodePath("AnimationPlayer"), Animation::TYPE_ANIMATION, 30 / 30.0f, 63 / 30.0f, { 1.5, 2.1 }, true);
	}

	SUBCASE("terminal key rounds up") {
		// (float)2.2 = 2.2000000477 equals to, and is greater than the double key time 2.2.
		const Ref<Animation> source = make_event_source(2.2, { 1.5, 2.2 });
		const Vector<Ref<Animation>> parts = run_slices(source, cuts_to_slices({ { "end", 30, 66 } }, 30.0f, 2.2));
		REQUIRE(parts[0].is_valid());
		check_events(source, parts[0], NodePath("Cube"), Animation::TYPE_METHOD, 30 / 30.0f, 66 / 30.0f, { 1.5, 2.2 }, true);
		check_events(source, parts[0], NodePath("AnimationPlayer"), Animation::TYPE_ANIMATION, 30 / 30.0f, 66 / 30.0f, { 1.5, 2.2 }, true);
	}

	SUBCASE("key just beyond the source end") {
		// The double 2.1 + 1e-9 and the double 2.1 are the same float, but the key lies after the length.
		const double beyond = 2.1 + 1e-9;
		REQUIRE(float(beyond) == float(2.1));
		const Ref<Animation> source = make_event_source(2.1, { 1.5, beyond });
		const Vector<Ref<Animation>> parts = run_slices(source, cuts_to_slices({ { "end", 30, 63 } }, 30.0f, 2.1));
		REQUIRE(parts[0].is_valid());
		check_events(source, parts[0], NodePath("Cube"), Animation::TYPE_METHOD, 30 / 30.0f, 63 / 30.0f, { 1.5 }, true);
		check_events(source, parts[0], NodePath("AnimationPlayer"), Animation::TYPE_ANIMATION, 30 / 30.0f, 63 / 30.0f, { 1.5 }, true);
	}

	SUBCASE("long source, one frame short") {
		// A cut one 240 fps frame before the end must not take the key at the source end.
		const struct {
			double length;
			int from_frame;
			int end_frame; // The source end frame.
		} sources[] = { { 1000.0, 239760, 240000 }, { 10000.0, 2399880, 2400000 }, { 40000.0, 9599880, 9600000 } };
		const float fps = 240.0f;
		for (const auto &s : sources) {
			INFO(vformat("length %f", s.length));
			const double late = s.length - 0.5;
			const Ref<Animation> source = make_event_source(s.length, { late, s.length });
			source->remove_track(1); // Method track only.
			const Vector<Ref<Animation>> parts = run_slices(source, cuts_to_slices({ { "short", s.from_frame, s.end_frame - 1 }, { "full", s.from_frame, s.end_frame } }, fps, s.length));
			REQUIRE(parts[0].is_valid());
			REQUIRE(parts[1].is_valid());
			const float from = s.from_frame / fps;
			check_events(source, parts[0], NodePath("Cube"), Animation::TYPE_METHOD, from, (s.end_frame - 1) / fps, { late }, true);
			check_events(source, parts[1], NodePath("Cube"), Animation::TYPE_METHOD, from, s.end_frame / fps, { late, s.length }, true);
		}
	}

	SUBCASE("frame end rule") {
		const struct {
			double length;
			float fps;
			int end_frame;
		} cases[] = {
			{ 2.0, 30, 60 },
			{ 2.1, 30, 63 },
			{ 1000, 240, 240000 },
			{ 10000, 240, 2400000 },
			{ 40000, 240, 9600000 },
			{ 2.105, 30, 63 }, // 63.15 frames: round, not ceil.
			{ 2.12, 30, 64 }, // 63.6 frames: round, not floor.
		};
		for (const auto &c : cases) {
			INFO(vformat("length %f, fps %f, end frame %d", c.length, c.fps, c.end_frame));
			CHECK_FALSE(ResourceImporterScene::_slice_reaches_source_end(c.end_frame - 1, c.fps, c.length));
			CHECK(ResourceImporterScene::_slice_reaches_source_end(c.end_frame, c.fps, c.length));
			CHECK(ResourceImporterScene::_slice_reaches_source_end(c.end_frame + 1, c.fps, c.length));
		}
	}

	SUBCASE("import slice settings reach the source end") {
		// Through _post_fix_animations, which reads the slice settings and sets the source-end flag.
		const Ref<Animation> source = make_event_source(2.1, { 1.5, 2.1 });
		Node3D *root = memnew(Node3D);
		AnimationPlayer *player = memnew(AnimationPlayer);
		player->set_name("AnimationPlayer");
		Ref<AnimationLibrary> library;
		library.instantiate();
		library->add_animation("Take", source);
		player->add_animation_library(StringName(), library);
		root->add_child(player);
		Dictionary take;
		take["slices/amount"] = 1;
		take["slice_1/name"] = "end";
		take["slice_1/start_frame"] = 30;
		take["slice_1/end_frame"] = 63;
		take["slice_1/loop_mode"] = int(Animation::LOOP_NONE);
		take["slice_1/save_to_file/enabled"] = false;
		take["slice_1/save_to_file/path"] = String();
		take["slice_1/save_to_file/keep_custom_tracks"] = false;
		Dictionary animation_data;
		animation_data["Take"] = take;
		Ref<ResourceImporterScene> scene_importer;
		scene_importer.instantiate();
		LocalVector<Pair<Ref<Animation>, String>> saves;
		scene_importer->_post_fix_animations(root, root, Dictionary(), animation_data, 30.0f, false, saves);
		const Ref<Animation> part = player->has_animation("end") ? player->get_animation("end") : Ref<Animation>();
		if (expect(part.is_valid(), "no slice \"end\".")) {
			check_events(source, part, NodePath("Cube"), Animation::TYPE_METHOD, 30 / 30.0f, 63 / 30.0f, { 1.5, 2.1 }, true);
			check_events(source, part, NodePath("AnimationPlayer"), Animation::TYPE_ANIMATION, 30 / 30.0f, 63 / 30.0f, { 1.5, 2.1 }, true);
		}
		memdelete(root);
	}
}

static Ref<Animation> make_bezier_source(bool p_enabled) {
	Ref<Animation> source;
	source.instantiate();
	source->set_length(2.0);
	const int track = source->add_track(Animation::TYPE_BEZIER);
	source->track_set_path(track, NodePath("Cube:position:y"));
	source->bezier_track_insert_key(track, 0.1, 0, Vector2(), Vector2(0.2, 0.3));
	source->bezier_track_insert_key(track, 0.9, 1, Vector2(-0.2, 0), Vector2(0.3, 0.5));
	source->bezier_track_insert_key(track, 1.5, -1, Vector2(-0.2, 0.4), Vector2());
	source->track_set_enabled(track, p_enabled);
	return source;
}

// Slices a one-track animation with straight Bezier segments through the scene importer's slicer.
static Ref<Animation> slice_straight_track(const Vector<Vector2> &p_keys, float p_from, float p_to, Ref<Animation> &r_source) {
	r_source.instantiate();
	r_source->set_length(MAX(1.0, double(p_keys[p_keys.size() - 1].x)));
	const int track = r_source->add_track(Animation::TYPE_BEZIER);
	r_source->track_set_path(track, NodePath("node:position:x"));
	for (int i = 0; i < p_keys.size(); i++) {
		const Vector2 in_handle = i > 0 ? (p_keys[i - 1] - p_keys[i]) / 3.0 : Vector2();
		const Vector2 out_handle = i + 1 < p_keys.size() ? (p_keys[i + 1] - p_keys[i]) / 3.0 : Vector2();
		r_source->bezier_track_insert_key(track, p_keys[i].x, p_keys[i].y, in_handle, out_handle);
	}
	Array slices;
	// The cut ends lie off the frame grid and before the source end.
	push_slice(slices, "cut", p_from, p_to, false);
	return run_slices(r_source, slices)[0];
}

// Largest error of the slice against the source in [p_t0, p_t1] (slice time), 1 microsecond steps.
static double slice_error(const Ref<Animation> &p_part, const Ref<Animation> &p_source, double p_from, double p_t0, double p_t1) {
	double max_error = 0.0;
	double worst = 0.0;
	for (double t = p_t0; t <= p_t1 + 1e-12; t += 1e-6) {
		const double error = Math::abs(double(p_part->bezier_track_interpolate(0, t)) - double(p_source->bezier_track_interpolate(0, p_from + t)));
		if (error > max_error) {
			max_error = error;
			worst = t;
		}
	}
	MESSAGE(String(vformat("largest slice error %s at slice time %.9f: slice %f, source %f", String::num_scientific(max_error), worst, p_part->bezier_track_interpolate(0, worst), p_source->bezier_track_interpolate(0, p_from + worst))));
	return max_error;
}

// Samples the slice at 240 Hz against source track 0 and checks the largest error.
static void check_curve(const Ref<Animation> &p_source, const Ref<Animation> &p_part, int p_track, float p_from, float p_to, const String &p_where) {
	double max_error = 0.0;
	double worst = 0.0;
	const int samples = int(Math::ceil(double(p_to - p_from) * 240.0));
	for (int s = 0; s <= samples; s++) {
		const double t = MIN(double(p_to - p_from), s / 240.0);
		const double error = Math::abs(double(p_part->bezier_track_interpolate(p_track, t)) - double(p_source->bezier_track_interpolate(0, double(p_from) + t)));
		if (error > max_error) {
			max_error = error;
			worst = t;
		}
	}
	CHECK_MESSAGE(max_error <= TOL, String(p_where + ": slice differs from the source curve by " + String::num_scientific(max_error) + vformat(" at %f s.", worst)));
}

TEST_CASE("[ResourceImporterScene] Slices keep Bezier tracks") {
	const float fps = 100.0f;
	const struct {
		Cut cut;
		Vector<double> times;
	} rows[] = {
		{ { "A", 0, 100 }, { 0, 0.1, 0.9, 1.0 } },
		{ { "B", 100, 200 }, { 0, 0.5, 1.0 } },
		{ { "C", 30, 70 }, { 0, 0.4 } },
	};

	for (const bool enabled : { true, false }) {
		SUBCASE(enabled ? "curve and keys" : "disabled Bezier track keeps disabled") {
			const Ref<Animation> source = make_bezier_source(enabled);
			const Vector<Ref<Animation>> parts = run_slices(source, cuts_to_slices({ rows[0].cut, rows[1].cut, rows[2].cut }, fps, source->get_length()));
			for (int i = 0; i < 3; i++) {
				const String where = String(rows[i].cut.name) + " Cube:position:y";
				REQUIRE(parts[i].is_valid());
				const int track = parts[i]->find_track(NodePath("Cube:position:y"), Animation::TYPE_BEZIER);
				if (!expect(track >= 0, String(where + ": no Bezier track in the slice."))) {
					continue;
				}
				CHECK(parts[i]->track_is_enabled(track) == enabled);
				check_times(track_times(parts[i], track), rows[i].times, where);
				check_curve(source, parts[i], track, rows[i].cut.from_frame / fps, rows[i].cut.end_frame / fps, where);
			}
		}
	}

	SUBCASE("Bezier key at the source end") {
		// to = 63 / 30.0f lies 95 ns before the key at 2.1 s; the source-end rule puts that key at the slice length.
		Ref<Animation> source;
		source.instantiate();
		source->set_length(2.1);
		const int track = source->add_track(Animation::TYPE_BEZIER);
		source->track_set_path(track, NodePath("Cube:position:y"));
		source->bezier_track_insert_key(track, 0.9, 0, Vector2(), Vector2(0.3, 0.5));
		source->bezier_track_insert_key(track, 2.1, 1, Vector2(-0.3, 0.4), Vector2());
		const Ref<Animation> part = run_slices(source, cuts_to_slices({ { "end", 30, 63 } }, 30.0f, 2.1))[0];
		REQUIRE(part.is_valid());
		const int dst = part->find_track(NodePath("Cube:position:y"), Animation::TYPE_BEZIER);
		if (expect(dst >= 0, "end: no Bezier track in the slice.")) {
			check_times(track_times(part, dst), { 0, part->get_length() }, "end Cube:position:y");
			if (part->track_get_key_count(dst) == 2) {
				CHECK(part->track_get_key_time(dst, 1) == part->get_length());
				CHECK(part->bezier_track_get_key_value(dst, 1) == doctest::Approx(1.0).epsilon(TOL));
			}
			check_curve(source, part, dst, 30 / 30.0f, 63 / 30.0f, "end Cube:position:y");
		}
	}

	// A cut a few microseconds from a key leaves a segment shorter than Animation's key time tolerance
	// (1e-5 s). The slicer drops it; the rest of the curve stays exact.
	SUBCASE("Cut 5 microseconds after the last key inside the slice") {
		const double b = double(float(0.2));
		Ref<Animation> source;
		const Ref<Animation> part = slice_straight_track({ Vector2(0, 0), Vector2(b - 5e-6, 1), Vector2(b + 20e-6, 2) }, 0.0f, float(b), source);
		REQUIRE(part.is_valid());
		CHECK(part->track_get_key_count(0) > 0);
		const double at_mid = Math::abs(double(part->bezier_track_interpolate(0, 0.1)) - double(source->bezier_track_interpolate(0, 0.1)));
		// Animation::_find treats a time within 1e-5 s of a key as that key (animation.cpp:2420), so
		// the source itself plays the next segment there; compare up to that window.
		const double outside = slice_error(part, source, 0.0, 0.0, b - 5e-6 - 1.1e-5);
		const double window = slice_error(part, source, 0.0, b - 5e-6 - 1.1e-5, b);
		MESSAGE(String("end cut: error at 0.1 s " + String::num_scientific(at_mid) + ", up to 11 us before the last key " + String::num_scientific(outside) + ", from there to the slice end " + String::num_scientific(window) + vformat(", %d keys", part->track_get_key_count(0))));
		CHECK(at_mid <= TOL);
		CHECK(outside <= TOL);
		// The dropped segment holds the value of the key at b - 5 us; the source reaches 1.2 at b.
		for (const double t : { b - 2.5e-6, b }) {
			CHECK_MESSAGE(part->bezier_track_interpolate(0, t) == doctest::Approx(1.0).epsilon(TOL), String(vformat("end cut: %f at slice time %.9f, expected the held 1.", part->bezier_track_interpolate(0, t), t)));
		}
	}
	SUBCASE("Cut 5 microseconds before the first key inside the slice") {
		const double a = double(float(1.0 / 30.0));
		const double to = double(float(0.2));
		Ref<Animation> source;
		const Ref<Animation> part = slice_straight_track({ Vector2(0, 0), Vector2(a + 5e-6, 1), Vector2(1, 1) }, float(a), float(to), source);
		REQUIRE(part.is_valid());
		CHECK(part->track_get_key_count(0) > 0);
		const double first_key = part->track_get_key_count(0) > 0 ? part->track_get_key_time(0, 0) : 1.0;
		const double at_zero = Math::abs(double(part->bezier_track_interpolate(0, 0.0)) - double(source->bezier_track_interpolate(0, a)));
		const double outside = slice_error(part, source, a, 5e-6, to - a);
		MESSAGE(String("start cut: first key at " + String::num_scientific(first_key) + " s, error at 0 " + String::num_scientific(at_zero) + ", after the first key " + String::num_scientific(outside)));
		CHECK(outside <= TOL);
		CHECK(first_key <= 1e-5);
		// The dropped segment holds the value of the key at a + 5 us; the source is about 0.99985 at a.
		for (const double t : { 0.0, 2.5e-6 }) {
			CHECK_MESSAGE(part->bezier_track_interpolate(0, t) == doctest::Approx(1.0).epsilon(TOL), String(vformat("start cut: %f at slice time %.9f, expected the held 1.", part->bezier_track_interpolate(0, t), t)));
		}
	}
	SUBCASE("Cut 20 microseconds after a key at 3 s") {
		// 2e-5 s lies inside the relative tolerance 1e-5 * 3 s and outside an absolute 1e-5 s. The slice
		// starts at 0, so slice and source times agree.
		const double to = double(float(3.00002));
		REQUIRE(to - 3.0 > 1.5e-5);
		REQUIRE(to - 3.0 < 2.5e-5);
		Ref<Animation> source;
		const Ref<Animation> part = slice_straight_track({ Vector2(0, 0), Vector2(3, 1), Vector2(3.0001, 2) }, 0.0f, float(to), source);
		REQUIRE(part.is_valid());
		CHECK(part->track_get_key_count(0) > 0);
		CHECK(part->bezier_track_interpolate(0, 1.5) == doctest::Approx(source->bezier_track_interpolate(0, 1.5)).epsilon(TOL));
		// The source reaches about 1.2 at the cut; the dropped segment holds the key value 1.
		for (const double t : { 3.00001, to }) {
			CHECK_MESSAGE(part->bezier_track_interpolate(0, t) == doctest::Approx(1.0).epsilon(TOL), String(vformat("cut above 1 s: %f at slice time %.9f, expected the held 1.", part->bezier_track_interpolate(0, t), t)));
		}
	}
	SUBCASE("Keys past the source length") {
		// Animation::bezier_track_interpolate() uses the keys up to the length. With one such key the source
		// plays its value, with none it plays 0. With two or more, a key past the length still shapes the curve.
		const struct {
			const char *name;
			Vector<Vector2> keys;
		} key_rows[] = {
			{ "one key inside", { Vector2(0, 3), Vector2(2, 2) } },
			{ "no key inside", { Vector2(1.5, 1.5), Vector2(2, 2) } },
			{ "two keys inside", { Vector2(0, 0), Vector2(1, 1) } },
			{ "two keys inside, one past", { Vector2(0, 0), Vector2(0.5, 0.5), Vector2(2, 0) } },
		};
		for (const auto &row : key_rows) {
			Ref<Animation> source;
			source.instantiate();
			source->set_length(1.0);
			const int track = source->add_track(Animation::TYPE_BEZIER);
			source->track_set_path(track, NodePath("Cube:position:y"));
			for (const Vector2 &key : row.keys) {
				source->bezier_track_insert_key(track, key.x, key.y, Vector2(), Vector2(0.2, 0));
			}
			const Ref<Animation> part = run_slices(source, cuts_to_slices({ { "all", 0, 30 } }, 30.0f, 1.0))[0];
			REQUIRE(part.is_valid());
			const int dst = part->find_track(NodePath("Cube:position:y"), Animation::TYPE_BEZIER);
			if (expect(dst >= 0, String(row.name) + ": no Bezier track in the slice.")) {
				check_curve(source, part, dst, 0.0f, 1.0f, row.name);
			}
		}
	}
}

struct BezierKey {
	double time;
	real_t value;
	Vector2 in;
	Vector2 out;
};

// Key 1 is BALANCED: its handles point in opposite directions.
static const BezierKey ROOT_SCALE_KEYS[] = { { 0.0, 1.0, Vector2(-0.1, 0.2), Vector2(0.25, 0.5) }, { 1.0, -2.0, Vector2(-0.2, 0.4), Vector2(0.3, -0.6) } };

static int add_bezier_track(const Ref<Animation> &p_anim, const String &p_path) {
	const int track = p_anim->add_track(Animation::TYPE_BEZIER);
	p_anim->track_set_path(track, NodePath(p_path));
	for (const BezierKey &key : ROOT_SCALE_KEYS) {
		p_anim->bezier_track_insert_key(track, key.time, key.value, key.in, key.out);
	}
	p_anim->bezier_track_set_key_handle_mode(track, 1, Animation::HANDLE_MODE_BALANCED);
	return track;
}

// Checks every key against ROOT_SCALE_KEYS with values and handle y multiplied by p_factor.
static void check_bezier_scaled(const Ref<Animation> &p_anim, int p_track, real_t p_factor) {
	INFO(vformat("%s, factor %f", String(p_anim->track_get_path(p_track)), p_factor));
	if (!expect(p_anim->track_get_key_count(p_track) == 2, "expected 2 keys.")) {
		return;
	}
	for (int k = 0; k < 2; k++) {
		const BezierKey &key = ROOT_SCALE_KEYS[k];
		CHECK(p_anim->bezier_track_get_key_value(p_track, k) == doctest::Approx(key.value * p_factor));
		const Vector2 in = p_anim->bezier_track_get_key_in_handle(p_track, k);
		const Vector2 out = p_anim->bezier_track_get_key_out_handle(p_track, k);
		CHECK(in.x == doctest::Approx(key.in.x));
		CHECK(in.y == doctest::Approx(key.in.y * p_factor));
		CHECK(out.x == doctest::Approx(key.out.x));
		CHECK(out.y == doctest::Approx(key.out.y * p_factor));
	}
	CHECK(p_anim->bezier_track_get_key_handle_mode(p_track, 1) == Animation::HANDLE_MODE_BALANCED);
}

static void add_player(Node *p_parent, const Ref<Animation> &p_anim) {
	AnimationPlayer *player = memnew(AnimationPlayer); // Root node "..": p_parent.
	player->set_name("P");
	Ref<AnimationLibrary> library;
	library.instantiate();
	library->add_animation("Take", p_anim);
	player->add_animation_library(StringName(), library);
	p_parent->add_child(player);
}

static Node *add_named(Node *p_parent, Node *p_child, const String &p_name) {
	p_child->set_name(p_name);
	p_parent->add_child(p_child);
	return p_child;
}

TEST_CASE("[ResourceImporterScene] Root scale scales Bezier position tracks of Node3D nodes") {
	const Vector3 scale(2, 3, 4);

	SUBCASE("one player") {
		Node3D *root = memnew(Node3D);
		root->set_name("Root");
		add_named(root, memnew(Node3D), "Cube");
		add_named(root, memnew(Node2D), "Flat");
		Ref<Animation> anim;
		anim.instantiate();
		anim->set_length(1.0);
		const int x = add_bezier_track(anim, "Cube:position:x");
		const int y = add_bezier_track(anim, "Cube:position:y");
		const int z = add_bezier_track(anim, "Cube:position:z");
		const int unchanged[] = { add_bezier_track(anim, "Cube:rotation:x"), add_bezier_track(anim, "Cube:scale:y"), add_bezier_track(anim, "Flat:position:x"), add_bezier_track(anim, "Missing:position:x") };
		const int position = anim->add_track(Animation::TYPE_POSITION_3D);
		anim->track_set_path(position, NodePath("Cube"));
		anim->position_track_insert_key(position, 0.0, Vector3(1, 1, 1));
		add_player(root, anim);
		root->get_node(NodePath("P"))->set_name("AnimationPlayer");

		_apply_permanent_scale_to_descendants(root, scale);

		check_bezier_scaled(anim, x, 2);
		check_bezier_scaled(anim, y, 3);
		check_bezier_scaled(anim, z, 4);
		for (int track : unchanged) {
			check_bezier_scaled(anim, track, 1);
		}
		CHECK(Vector3(anim->track_get_key_value(position, 0)).is_equal_approx(scale));
		memdelete(root);
	}

	SUBCASE("shared animation") {
		enum Kind {
			NONE,
			NODE_3D,
			NODE_2D,
		};
		const struct {
			Kind under_a;
			Kind under_b;
			real_t factor;
		} rows[] = { { NODE_3D, NONE, 2 }, { NODE_3D, NODE_3D, 2 }, { NODE_3D, NODE_2D, 1 }, { NONE, NONE, 1 } };
		for (const auto &row : rows) {
			for (const bool a_first : { true, false }) {
				INFO(vformat("under A %d, under B %d, A first %s", int(row.under_a), int(row.under_b), a_first ? "yes" : "no"));
				Ref<Animation> anim;
				anim.instantiate();
				anim->set_length(1.0);
				const int track = anim->add_track(Animation::TYPE_BEZIER);
				anim->track_set_path(track, NodePath("Cube:position:x"));
				anim->bezier_track_insert_key(track, 0.0, 1.0, Vector2(), Vector2(0.25, 0.5));
				Node3D *root = memnew(Node3D);
				root->set_name("Root");
				for (int i = 0; i < 2; i++) {
					const bool is_a = (i == 0) == a_first;
					Node *holder = add_named(root, memnew(Node3D), is_a ? "A" : "B");
					const Kind kind = is_a ? row.under_a : row.under_b;
					if (kind == NODE_3D) {
						add_named(holder, memnew(Node3D), "Cube");
					} else if (kind == NODE_2D) {
						add_named(holder, memnew(Node2D), "Cube");
					}
					add_player(holder, anim);
				}

				ERR_PRINT_OFF;
				_apply_permanent_scale_to_descendants(root, scale);
				ERR_PRINT_ON;

				CHECK(anim->bezier_track_get_key_value(track, 0) == doctest::Approx(row.factor));
				CHECK(anim->bezier_track_get_key_out_handle(track, 0).y == doctest::Approx(0.5 * row.factor));
				CHECK(anim->bezier_track_get_key_out_handle(track, 0).x == doctest::Approx(0.25));
				memdelete(root);
			}
		}
	}
}

} // namespace TestResourceImporterScene

#endif // TOOLS_ENABLED
