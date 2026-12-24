/**************************************************************************/
/*  test_betsy.h                                                          */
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

#include "../image_compress_betsy.h"

#include "core/config/project_settings.h"
#include "core/input/input.h"
#include "core/object/worker_thread_pool.h"
#include "core/os/os.h"
#include "servers/display/display_server_headless.h"
#include "tests/test_macros.h"

namespace TestBetsy {

#ifdef THREADS_ENABLED

struct CompressFromPool {
	BetsyCompressor compressor;
	Ref<Image> image = Image::create_empty(4, 4, false, Image::FORMAT_RGB8);
	int task_count = 0;
	SafeNumeric<int> started;
	SafeFlag initialized;
	SafeNumeric<int> fallbacks;

	void init() {
		compressor.init();
		initialized.set();
	}

	static void run(void *p_userdata, uint32_t p_index) {
		CompressFromPool *self = static_cast<CompressFromPool *>(p_userdata);
		// Hold this thread until every pool thread runs one of the tasks.
		self->started.increment();
		while (self->started.get() < self->task_count) {
			OS::get_singleton()->delay_usec(100);
		}
		if (p_index == 0 && !self->initialized.is_set()) {
			self->init();
		}
		while (!self->initialized.is_set()) {
			OS::get_singleton()->delay_usec(100);
		}
		if (self->compressor.compress(BETSY_FORMAT_BC1, self->image.ptr()) == ERR_CANT_CREATE) {
			self->fallbacks.increment();
		}
	}
};

static void run_on_every_worker_thread(void (*p_func)(void *, uint32_t), void *p_userdata) {
	WorkerThreadPool *pool = WorkerThreadPool::get_singleton();
	const int task_count = pool->get_thread_count();
	const uint64_t deadline = OS::get_singleton()->get_ticks_msec() + 20000;
	WorkerThreadPool::GroupID group = pool->add_native_group_task(p_func, p_userdata, task_count, task_count, true);
	while (!pool->is_group_task_completed(group) && OS::get_singleton()->get_ticks_msec() < deadline) {
		OS::get_singleton()->delay_usec(1000);
	}
	// A blocked worker thread cannot be recovered. The rest of the test run would hang on it.
	CRASH_COND_MSG(!pool->is_group_task_completed(group), "The Betsy compressor blocked the worker threads that wait for it.");
	pool->wait_for_group_task_completion(group);
}

static void compress_from_every_worker_thread(bool p_init_in_pool) {
	// The headless display server keeps the compressor from creating a rendering device.
	// Each call then returns ERR_CANT_CREATE, which is enough to test the command queue.
	memnew(Input);
	memnew(DisplayServerHeadless);

	CompressFromPool state;
	if (!p_init_in_pool) {
		state.init();
	}

	state.task_count = WorkerThreadPool::get_singleton()->get_thread_count();
	run_on_every_worker_thread(&CompressFromPool::run, &state);

	CHECK_EQ(state.fallbacks.get(), state.task_count);

	state.compressor.finish();
}

TEST_CASE("[Betsy] Compress from every worker thread at the same time") {
	compress_from_every_worker_thread(false);
}

TEST_CASE("[Betsy] Initialize from a worker thread while all others are busy") {
	compress_from_every_worker_thread(true);
}

static void compress_without_cache(void *p_userdata, uint32_t p_index) {
	Ref<Image> ldr = Image::create_empty(4, 4, false, Image::FORMAT_RGB8);
	Ref<Image> hdr = Image::create_empty(4, 4, false, Image::FORMAT_RGBF);
	for (int i = 0; i < 20; i++) {
		if (_betsy_compress_s3tc(ldr.ptr(), Image::USED_CHANNELS_RGB) == ERR_CANT_CREATE &&
				_betsy_compress_bptc(hdr.ptr(), Image::USED_CHANNELS_RGB, Image::BPTC_DETECT) == ERR_CANT_CREATE) {
			static_cast<SafeNumeric<int> *>(p_userdata)->increment();
		}
	}
}

TEST_CASE("[Betsy] Compress from every worker thread without a cached compressor") {
	memnew(Input);
	memnew(DisplayServerHeadless);

	const String setting = "rendering/textures/vram_compression/cache_gpu_compressor";
	const Variant previous = GLOBAL_GET(setting);
	ProjectSettings::get_singleton()->set_setting(setting, false);

	SafeNumeric<int> fallbacks;
	run_on_every_worker_thread(&compress_without_cache, &fallbacks);
	CHECK_EQ(fallbacks.get(), 20 * WorkerThreadPool::get_singleton()->get_thread_count());

	ProjectSettings::get_singleton()->set_setting(setting, previous);
}

#endif // THREADS_ENABLED

} // namespace TestBetsy
