# Compatibility: reflection probes with Update Always are not black

Branch: [`fix/compat-probe-update-always`](https://github.com/lefx-gmbh/godot/tree/fix/compat-probe-update-always), on top of Godot `master`. It is in `fixes/master`, `fixes/4.8` and `fixes/4.7`.

## Problem

You use the Compatibility renderer and a `ReflectionProbe` with `update_mode` set to Always. Mirrors in the probe are black. If the probe was in the Once mode before, the mirrors keep the old reflection, and it does not follow moving objects.

## Cause and fix

A probe first renders the scene into the six faces of a cubemap. Then a filter makes the versions for rough surfaces and writes the final reflection. The filter draws one large triangle for each face.

After the scene render, Godot still skips triangles that face away from the camera. The triangle of the filter counts as one of these. In the Always mode, the filter runs directly after the scene render, so the triangle was skipped and nothing was written. In the Once mode, the filter runs in a later frame, after another part of the renderer has turned the skipping off.

The filter now turns the skipping off itself, as the other effects of the renderer do.

File: `drivers/gles3/effects/cubemap_filter.cpp`.

## Open or closed pull requests for Godot

We searched on 26 December 2026 and found none for this problem. A comment in #104041 says that it helps to do the scene render and the filter in two different frames. That matches this cause.

## What you must do

Nothing. If you changed a probe to Once because of this problem, you can change it back to Always.

## Measured

We ran the tests on the official 4.7.2 build, and on `fixes/master`, `fixes/4.8` and `fixes/4.7` before and after this fix. "Before" was the same on all four builds. "With the fix" was the same on all three branches. We ran the second test only on 4.7.2 and on `fixes/4.8`. For the last three tests, we changed the probe to Once in the same scene and compared the pictures. With the fix, the largest difference in a color value is 4 of 255.

| Test, probe with Update Always | Before | With the fix |
| --- | --- | --- |
| Mirror sphere next to two cubes | black | shows the cubes |
| The probe changes from Once to Always, then a cube moves | old reflection | the reflection follows |
| A cube moves | black | the reflection follows, same picture as Once |
| A second probe with Update Once in the same scene | black, the second probe is right | both right, same picture as Once |
| A sky and six mirrors with roughness 0.0 to 1.0 | no reflection of the sky and the cubes | same picture as Once |

We rebuilt this Godot issue:

- [#104041](https://github.com/godotengine/godot/issues/104041): a metal cube with a probe, over two colored planes. The project has no camera, no light and no sky, so we added them. On the official 4.7.2 build, the bottom of the cube is black, also after we move the cube. Godot `master` with only the fix for [lights of other views](fix-compat-lights-other-views.md) gives the same result. On `fix/compat-probe-update-always`, `fixes/master`, `fixes/4.8` and `fixes/4.7`, it shows the planes, and the picture is the same as with Once.

We also ran the first test as a web export in Chrome (WebGL 2), with the export template of `fixes/4.7`. It fails with the official 4.7.2 template, and passes with ours.

## Limits

- Objects can still be missing in the reflection if the scene has lights with shadows. That is another fault. See [Compatibility: several views in one frame do not mix up their lights](fix-compat-lights-other-views.md). The branches with all fixes have both.
- A probe with Update Always renders the scene six times in each frame, as Godot documents. Before this fix, Godot did this work too, but the result was not visible.
- In Godot 4.7.2 and in `fixes/4.7`, surfaces near the edge of the probe box can be too dark or black. This is another fault, and Godot fixed it in 4.8 ([#122236](https://github.com/godotengine/godot/pull/122236)).
- Not tested: other platforms than Windows, apart from the web test above, and XR.

## Workaround without this fix

Use Update Once, and move the probe a very small distance when the reflection must change. The probe then renders again. In our tests, a move of 0.001 was enough. The new reflection is complete after several frames.

## Cost

We did not measure the cost. The fix adds one OpenGL call for each filter step. The filter now draws its triangles in the Always mode, which it did not do before.

## Tests

No automated test, because the check needs a rendered image. To check it by hand:

1. Make a scene in the Compatibility renderer with a `WorldEnvironment`, some colored cubes, and a sphere with metallic 1.0 and roughness 0.0.
2. Add a `ReflectionProbe` over them and set `update_mode` to Always.
3. Run the scene.

On an unchanged build, the sphere is black. With the fix, it shows the cubes, and the reflection follows when a cube moves.
