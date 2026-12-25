# Compatibility: GPU texture compression does not crash the main thread

Branch: [`fix/local-rendering-device-singleton`](https://github.com/lefx-gmbh/godot/tree/fix/local-rendering-device-singleton), on top of Godot `master`. It is in `fixes/master`, `fixes/4.8` and `fixes/4.7`.

## Problem

Your project uses the Compatibility renderer. You open it for the first time, and Godot imports textures with VRAM compression. The editor can crash during that import. A running project can crash in the same way when it calls `Image.compress()` on another thread.

The crash depends on the CPU load. It is rare on a quiet computer and more frequent on a busy one. Forward+ and Mobile are not affected.

## Cause and fix

A `RenderingDevice` is Godot's access to Vulkan, Direct3D 12 or Metal. Compatibility uses OpenGL and has no main device. Betsy, Godot's texture compressor for the GPU, creates its own local device there. Three things came together:

- The constructor of `RenderingDevice` made each device the global one if there was none. So the local device of Betsy became the global device.
- Betsy creates its device on another thread and then starts Vulkan. Until Vulkan is ready, the device has no context.
- The main thread continues to draw, for example the progress dialog of the import. `RendererViewport::_draw_viewport()` found a global device and used its context, which was null.

The main thread could also use a local device that another thread had already deleted.

A device now becomes the global one in `initialize()`, after it has its context, and only if it belongs to the main window. A local device has no window, so it never becomes the global one. File: `servers/rendering/rendering_device.cpp`.

## What changes for projects

This applies only to Compatibility. `RenderingServer.get_rendering_device()` and `RenderingServer.create_local_rendering_device()` now always return `null`, as the Godot documentation says. Before, they returned a device after the first compression on the GPU or after a lightmap bake. A script or an addon that used that device must now handle `null`.

If a project uses HDR 2D, a screenshot from the editor or from the running project in the Game view got an extra color conversion after the first compression. Now it does not.

## Measured

[#123127](https://github.com/godotengine/godot/issues/123127) shows this crash with a backtrace. We got a crash with the same calls, from the progress dialog to the null context. Our way there was different:

| | Report | Our test |
| --- | --- | --- |
| System | Ubuntu 24.04, X11, GTX 1080 | Windows 11, RTX 3070 |
| Godot | a 4.8 development build | `master` at 1d0a6fe97e8 |
| Import | changed import settings of textures in an open project | first import of a new project |

We did not have the project from the report, and we did not repeat its steps.

**Test.** We ran the new test alone, three times per build. "Without the fix" is the engine code of Godot `master` at 1d0a6fe97e8 with the new test.

| Build | Without the fix | With the fix |
| --- | --- | --- |
| `fix/local-rendering-device-singleton` | fails, 3 of 3 | passes, 3 of 3 |
| `fixes/master`, `fixes/4.8`, `fixes/4.7` | not measured | passes, 3 of 3 |

**Crash.** We used development builds on Windows with an RTX 3070. The first import has 16 textures and a fresh project for each run. 16 busy CPU threads ran beside it, because the crash is rare without load. The running project compresses one image on a worker thread. Another test with 12 compiler threads used the CPU during most of these runs. The table shows how many runs crashed:

| Build | First import, busy CPU | Running project |
| --- | ---: | ---: |
| Godot `master` at 1d0a6fe97e8 | 5 of 5 | 5 of 5 |
| `fix/local-rendering-device-singleton` | 0 of 5 | 0 of 5 |
| `fixes/master` | 0 of 5 | 0 of 5 |
| `fixes/4.8` | not measured | 0 of 5 |
| `fixes/4.7` | not measured | 0 of 5 |

With the fix, all 16 textures were imported in every run.

We also measured our own builds. They carry other changes too, and they are not the public branches. The table shows how many runs crashed on Windows:

| Build | Case | Without the fix | With the fix |
| --- | --- | ---: | ---: |
| Our own 4.8 build | first import, no extra load | 0 of 14 | 0 of 10 |
| Our own 4.8 build | first import, 16 busy CPU threads | 2 of 5 | 0 of 5 |
| Our own 4.8 build | running project | 5 of 5 | 0 of 10 |
| Our own 4.7 build | first import, no extra load | 4 of 5 | 0 of 10 |
| Our own 4.7 build | running project | 5 of 5 | 0 of 10 |

"No extra load" means that we added none. Other programs on the computer still used the CPU.

On Linux we used our own build of Godot `master` with a software renderer. The running project crashed in 9 of 10 runs without the fix, and in 0 of 10 with it. The first import crashed there only when we added a delay to the engine. The delay also gave the crash when we copied textures into an open project: 5 of 5 without the fix, 0 of 5 with it.

## Limits

- We did not test macOS, Android, iOS, exported projects, AMD and Intel graphics cards, OpenXR, or HDR output on an HDR screen.
- On `fixes/4.8` and `fixes/4.7` we did not measure the first import, and we did not measure the unchanged Godot releases.
- If the start of the main device fails, Android and iOS do not delete that device. It stays the global one. That was so before the fix too.
- A program that embeds Godot and uses a main device without a window does not get a global device. The open Godot pull request [#124665](https://github.com/godotengine/godot/pull/124665) is about such programs. We did not test this case.

## Cost

None at run time. The same check moved from the constructor to `initialize()`.

## Tests

`tests/servers/rendering/test_rendering_device.cpp`, one test case: `[RenderingDevice] Only a device with a main window becomes the singleton`. It needs no graphics card:

    godot --headless --test --test-case="*Only a device with a main window*"

To check the crash by hand, use a project with the Compatibility renderer and this script. Run it with `godot --path <project> --script res://test.gd`. Without the fix, it crashed in all of our runs:

```gdscript
extends SceneTree

func _init() -> void:
	WorkerThreadPool.add_task(_compress)

func _compress() -> void:
	OS.delay_msec(1000)
	Image.create_empty(64, 64, false, Image.FORMAT_RGB8).compress(Image.COMPRESS_S3TC)
	OS.delay_msec(3000)
	quit.call_deferred()
```
