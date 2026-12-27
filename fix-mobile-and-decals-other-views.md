# Several views in one frame do not mix up lights, decals and probes (Mobile), or decals (Compatibility)

Branch: [`fix/mobile-and-decals-other-views`](https://github.com/lefx-gmbh/godot/tree/fix/mobile-and-decals-other-views), on top of Godot `master`. It is in `fixes/master`, `fixes/4.8` and `fixes/4.7`. In `fixes/4.7`, it only changes the Mobile renderer, because Godot 4.7 has no decals in Compatibility.

For lights in the Compatibility renderer, see [Compatibility: several views in one frame do not mix up their lights](fix-compat-lights-other-views.md).

## Problem

Godot renders the 3D scene more than once in a frame. This occurs with a `SubViewport`, a split screen, or a `ReflectionProbe` with Update Always. A mesh is in two views, and one view then shows something that belongs only to the other view:

- **Mobile:** a light, a decal or the reflection of a `ReflectionProbe` appears at a wrong place. If the view has a light of its own, that light can count twice.
- **Compatibility:** a decal appears at a wrong place.

## Cause and fix

Before a view renders, Godot prepares the lights, decals and probes that this view can see, and gives each one a number. When it draws a mesh, it tests whether the current view has prepared the light. It compared the frame number, which is the same for all views of a frame. A light from another view passed the test, with its number from that view. The test now uses a number that is new for each view. It is the same for decals and probes.

Files: `servers/rendering/renderer_rd/forward_mobile/render_forward_mobile.cpp`, `servers/rendering/renderer_rd/storage_rd/light_storage.cpp` and `texture_storage.cpp` for Mobile, `drivers/gles3/rasterizer_scene_gles3.cpp` and `drivers/gles3/storage/texture_storage.cpp` for Compatibility.

## Open or closed pull requests for Godot

We searched on 27 December 2026 and found none for this problem. The issues #116317 and #123771 below are open.

## What you must do

Nothing. If you added a workaround, you can remove it.

## Measured

Each test renders a small scene and compares the picture with a second picture without the other view. We ran 27 tests in Mobile. "Before" is the official 4.7.2 build, and Godot `master` with only a fix for the editor. Both gave the same results. "With the fix" is `fix/mobile-and-decals-other-views`, `fixes/master`, `fixes/4.8` and `fixes/4.7`.

| Test in Mobile | Tests | Before | With the fix |
| --- | ---: | --- | --- |
| A light that only the other view sees (omni, spot, area) | 3 | light in the wrong view | right |
| The same, with an omni light that has a shadow | 3 | light in the wrong view | right |
| A light that only the other view sees, and the view has a light of its own | 3 | light wrong | right |
| A decal that only the other view sees | 1 | decal in the wrong view | right |
| A `ReflectionProbe` that only the other view sees | 1 | reflection in the wrong view | right |
| A `ReflectionProbe` with Update Always and the main view | 1 | light wrong | right |
| Two faces of a `ReflectionProbe` with Update Always | 2 | reflection wrong | right |
| Controls that were right before | 13 | right | right |

In Compatibility, the decal test fails on Godot `master` before the fix. It passes on `fix/mobile-and-decals-other-views`, `fixes/master` and `fixes/4.8`. The other 26 tests also pass in Compatibility on `fixes/master`, `fixes/4.8` and `fixes/4.7`. In Forward+, all 27 tests pass on these three branches.

We ran the projects from these Godot issues in the Mobile renderer. All of them fail on the official 4.7.2 build and on Godot `master` with only a fix for the editor. They pass on `fix/mobile-and-decals-other-views`, `fixes/master`, `fixes/4.8` and `fixes/4.7`.

- [#116317](https://github.com/godotengine/godot/issues/116317): a split screen. The second view shows a light spot that only the first view should have.
- [#123771](https://github.com/godotengine/godot/issues/123771): a rotating main camera and a `SubViewport`. We stopped the camera at 12 angles, with and without the second light. Before, the floor has a wrong light at one of the 12 angles, in both variants.
- [#105971](https://github.com/godotengine/godot/issues/105971): the main camera does not have the layer of the light, but the light shines on its cube when the `SubViewport` renders.

## Limits

- **Mobile, also with only one view: the light of a deleted object can appear.** This is another fault, and this fix does not change it. It occurs after 256 lights of one type were in view, and then a mesh has only lights that are out of view. The shader does not test the first light number of a mesh, so it reads old data. We saw this on the official 4.7.2 build.
- Not tested: other platforms than Windows, and XR.

## Workaround without this fix

Use the Forward+ renderer, if your platform supports it. All 27 tests pass there.

## Cost

We did not measure the cost. The fix only compares another number.

## Tests

No automated test, because the check needs a rendered image. To check it by hand:

1. Make a scene in the Mobile renderer with a large floor, a `Camera3D`, and a `WorldEnvironment` with ambient light.
2. Add an `OmniLight3D` without a shadow over one end of the floor. Point the camera at the other end, so that it does not see the light.
3. Add a `SubViewport` with its own `Camera3D` that sees the light. Set `render_target_update_mode` to Always.
4. Run the scene.

On an unchanged build, the main view shows the light on the floor at a wrong place. With the fix, it does not. For Compatibility, use a `Decal` in place of the light.
