# Compatibility: several views in one frame do not mix up their lights

Branch: [`fix/compat-lights-other-views`](https://github.com/lefx-gmbh/godot/tree/fix/compat-lights-other-views), on top of Godot `master`. It is in `fixes/master`, `fixes/4.8` and `fixes/4.7`.

## Problem

You use the Compatibility renderer, and Godot renders the 3D scene more than once in a frame. This occurs with a `SubViewport`, a split screen, or a `ReflectionProbe`. One view then uses the lights of another view:

- A mesh disappears, for example the whole floor. This occurs if a light with a shadow touches the mesh, and only the other view sees the light.
- A light appears at a wrong place. It moves with the camera of the other view.
- A light of the view counts twice, so the mesh is too bright.

Meshes can also disappear with only one view:

- A light loses its place in the shadow atlas, for example because the atlas gets other settings.
- A light is farther away than its `distance_fade_shadow`.
- A `ReflectionProbe` has `enable_shadows` off (the default). Objects near a light with a shadow are then missing in the reflection.

## Cause and fix

Two causes:

- **An old shadow number.** A light gets a number when it gets a shadow in a view, and it kept that number. In the next view, the light may have no place in the shadow atlas. Godot still planned a shadow pass for it, and then skipped that pass. The first pass also draws the ambient light and the emission, so the whole mesh was missing. Each view now clears the number first.
- **The frame number as the test.** Godot tests whether the current view has prepared a light. It compared the frame number, which is the same for all views of a frame. A light from another view passed the test, with the data of that view. The test now uses a number that is new for each view.

File: `drivers/gles3/rasterizer_scene_gles3.cpp`.

## Closed pull request for Godot

[#123051](https://github.com/godotengine/godot/pull/123051) by donth77 is for the Godot issue #123050 below. It was closed without a merge. The comment there says that Godot does not accept AI-generated pull requests or bug reports. We read its code on 26 December 2026, but did not build it. These are the differences:

- The pull request adds a test whether an omni or spot light has a place in the shadow atlas of the current view. If not, the light goes into the first pass. The mesh is then not skipped.
- It does not change the comparison of the frame number. From the code, a light that only another view sees can still appear at a wrong place.

## What you must do

Nothing. If you added a workaround, such as an extra light or a larger shadow atlas, you can remove it.

## Measured

Each test renders a small scene. Most tests compare the picture with a second picture without the other view. The others look for the missing object. We ran the 24 tests on the official 4.7.2 build, and on `fixes/master`, `fixes/4.8` and `fixes/4.7` before and after this fix. "Before" was the same on all four builds. "With the fix" was the same on all three branches.

| Test | Tests | Before | With the fix |
| --- | ---: | --- | --- |
| A light with a shadow that only the other view sees (`SubViewport` and main view, or two `SubViewport` nodes) | 4 | mesh missing | right |
| One of the two views has `positional_shadow_atlas_size` 0 | 2 | mesh missing | right |
| A light without a shadow that only the other view sees (omni, spot, area) | 3 | light in the wrong view | right |
| The same, and the view has a light of its own | 3 | own light twice | right |
| A `ReflectionProbe` with Update Always and the main view | 2 | mesh missing, or own light twice | right |
| Two faces of a `ReflectionProbe` with Update Always | 2 | reflection wrong | right |
| More lights with shadows than the renderer supports | 1 | a light twice | right |
| A light past its distance fade, or past its `distance_fade_shadow` | 2 | mesh missing | right |
| A `ReflectionProbe` with Update Once and `enable_shadows` off | 1 | objects missing in the reflection | right |
| One view, a light loses its place in the shadow atlas | 1 | mesh missing | right |
| Controls: other render order, probe with `enable_shadows` on | 3 | right | right |

The two tests with the faces of a probe also need the fix [Compatibility: reflection probes with Update Always are not black](fix-compat-probe-update-always.md). On `fix/compat-lights-other-views` alone, they still fail, because the reflection is black.

We ran the projects from these Godot issues in the Compatibility renderer. All of them fail on the official 4.7.2 build, and on Godot `master` with only the probe fix. They pass on `fix/compat-lights-other-views`, `fixes/master`, `fixes/4.8` and `fixes/4.7`.

- [#105971](https://github.com/godotengine/godot/issues/105971): the main camera does not have the layer of the light, but the light shines on its cube when the `SubViewport` renders. With the fix, the picture is the same with and without the `SubViewport`.
- [#116317](https://github.com/godotengine/godot/issues/116317): a split screen. The second view shows a light spot that only the first view should have. With the fix, it does not. The project uses the Mobile renderer. We changed it to Compatibility.
- [#123771](https://github.com/godotengine/godot/issues/123771): a rotating main camera and a `SubViewport`. We stopped the camera at 12 angles, with and without the second light. Before, the floor has a wrong light at one of the 12 angles, in both variants. With the fix, all pictures are right. The project uses the Mobile renderer. We changed it to Compatibility.
- [#123050](https://github.com/godotengine/godot/issues/123050): a `SubViewport` with `positional_shadow_atlas_size` 0 is empty. With the fix, it shows the scene. This issue is closed. The comment there says that Godot's rules do not allow bug reports made with AI.

We also ran three of the tests as a web export in Chrome (WebGL 2), with the export template of `fixes/4.7`. All three fail with the official 4.7.2 template, and all three pass with ours.

## Limits

- **This fix is only for lights in the Compatibility renderer.** The Mobile renderer had the same fault for lights, decals and reflection probes, and Compatibility had it for decals. Another fix removes it, also for the issues #105971, #116317 and #123771 in Mobile: [Several views in one frame do not mix up lights, decals and probes (Mobile), or decals (Compatibility)](fix-mobile-and-decals-other-views.md). `fixes/master`, `fixes/4.8` and `fixes/4.7` have both. On `fix/compat-lights-other-views` alone, the fault is still there.
- A light can get no shadow in a view, for example because there is no place in the atlas. It now shines without a shadow there. Before, the mesh was missing.
- Not tested: other platforms than Windows, apart from the web test above, and XR.

## Workaround without this fix

- For a `ReflectionProbe` with missing objects, turn on `enable_shadows`. We tested this.
- For a `SubViewport` with `positional_shadow_atlas_size` 0, use a larger size such as 256. This is from the report in #123050. It works with the project from that report.
- Use the Forward+ renderer, if your platform supports it. We ran four of the tests there, and all of them pass.

## Cost

We did not measure the cost. The fix changes one comparison and adds one assignment for each light and view.

## Tests

No automated test, because the check needs a rendered image. To check it by hand:

1. Make a scene in the Compatibility renderer with a large floor, a `Camera3D`, and a `WorldEnvironment` with ambient light.
2. Add an `OmniLight3D` with a shadow over one end of the floor. Point the camera at the other end, so that it does not see the light.
3. Add a `SubViewport` with its own `Camera3D` that sees the light. Set `render_target_update_mode` to Always.
4. Run the scene.

On an unchanged build, the floor is missing in the main view. With the fix, it is there, without the light.
