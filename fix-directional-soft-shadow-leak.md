# Soft sun shadows stay dark when the sun is low

Branch: [`fix/directional-soft-shadow-leak`](https://github.com/lefx-gmbh/godot/tree/fix/directional-soft-shadow-leak), on top of Godot `master`. It is in `fixes/master`, `fixes/4.8` and `fixes/4.7`.

## Problem

You use the Forward+ renderer and a `DirectionalLight3D` with shadows and **Angular Distance** above 0. The sun is low, and a large object far away casts a shadow on the area in front of the camera. Parts of that area are lit, although they are in full shadow. With **Angular Distance** 0 the same area is dark. A larger **Pancake Size** can hide the problem, but it makes the soft shadow filter slower.

## Cause and fix

The soft shadow filter first looks for objects between the surface and the light, the blockers. From the distance between blocker and surface it calculates the filter radius. It divided this distance by the depth of the blocker, measured from the near plane of the shadow camera.

This is correct when the near plane is at the light. A directional light has no position. The near plane moves with the camera and with the pancake size. Godot moves objects in front of this plane onto the plane. The depth of such a blocker is almost 0, so the filter radius became many times larger than the search radius. The filter then read places far outside the shadow, and the surface became lit.

The fix divides by the depth of the surface instead. The filter radius then never becomes larger than the search radius.

File: `servers/rendering/renderer_rd/shaders/scene_forward_lights_inc.glsl`, function `sample_directional_soft_shadow()`. An open pull request for Godot, [#125655](https://github.com/godotengine/godot/pull/125655) by Inv0ker1804, is older than this fix. It changes the same line to the same formula, and also limits the result.

## Measured

NVIDIA GeForce RTX 3070, driver 610.88, Vulkan, Forward+, soft shadow quality High, 4 splits, max distance 100 m, angular distance 0.53. "Before" is the same `fixes/*` branch without this fix. Its Forward+ shaders are the same as in Godot `master`, `4.8-stable` and `4.7.2-stable`.

Leak is the share of the sunlight that reaches a surface in full shadow: 0 is as dark as with angular distance 0, and 1 is fully lit. A wall 250 m away and 30 m high shades a panel. The sun is at 2 degrees. The values are the same on `fixes/master`, `fixes/4.8` and `fixes/4.7`.

| Test | Before | With the fix |
| --- | ---: | ---: |
| Panel 8 m from the camera, pancake size 20 (default) | 0.74 | 0.00 |
| The same, pancake size 40 | 0.74 | 0.00 |
| The same, pancake size 80 | 1.00 | 0.00 |
| The same, pancake size 300 | 0.02 | 0.00 |
| Panel in each split and on each split border, pancake size 40, worst of 14 cases | 1.00 | 0.00 |
| Moving camera, pancake size 40, worst of 98 frames | 0.99 | 0.00 |

We also rebuilt the Godot issue in the README from its text, with two scenes of our own. In one, a wall 80 m away shades a small box, with the sun at 4 degrees. In the other, a thin tall box is 120 m away, with the sun at 10 degrees. The pancake size is the default. On `fixes/master` and `fixes/4.7`, the leak is 0.99 and 1.00 before, and 0.00 with the fix. We did not have the scenes from the first report.

With the sun at 60 degrees, no pixel of the six test images changes by more than 6 of 255. With all objects that cast the shadow hidden, the low sun gives the same brightness and noise as before, so the fix adds no shadow acne there.

## Limits

- Only Forward+ has this filter for directional lights. Mobile and Compatibility do not use this code, so nothing changes there.
- The soft edge near the camera gets a little narrower. With the sun at 60 degrees, the edge of a pole's shadow is 7.0 cm wide instead of 8.3 cm just before the first split, and 4.0 cm instead of 4.3 cm just behind it. In that view, pixels at the edge change by up to 23 of 255.
- With **Pancake Size** 0, Godot cuts off objects in front of the near plane. Their shadow is then missing, also with angular distance 0. The fix does not change that.
- Omni, spot and area lights do not change.
- We measured on one graphics card, with Vulkan only.

## Cost

The fix adds no work to the shader. But a surface that was lit by mistake now gets the correct filter, and this can take more time or less time. GPU time for the full frame, 1084 x 1080, on `fixes/master`:

| Sun | Shadow atlas | Pancake size | Before | With the fix |
| --- | ---: | ---: | ---: | ---: |
| 60 degrees | 4096 | 40 | 0.36 ms | 0.36 ms |
| 60 degrees | 16384 | 40 | 1.21 ms | 1.20 ms |
| 2 degrees | 4096 | 40 | 0.49 ms | 0.54 ms |
| 2 degrees | 16384 | 40 | 1.65 ms | 2.75 ms |
| 2 degrees | 4096 | 300 | 2.53 ms | 2.39 ms |
| 2 degrees | 16384 | 300 | 8.34 ms | 4.14 ms |

So a low sun can cost more at the same pancake size: 0.05 ms with an atlas of 4096, and 1.10 ms with 16384. In this scene, only pancake size 300 hid the problem before. If you made the pancake size larger for that reason, you can make it small again, and the frame gets faster. With angular distance 0, the time does not change.

## Tests

No automated test, because the unit tests do not use a GPU. To check it by hand, use Forward+:

1. Add a ground plane, and a small box near the camera.
2. Add a `DirectionalLight3D` with shadows, 4 degrees above the horizon. Keep the default pancake size.
3. Add an opaque wall, 200 m wide and 20 m high, 80 m away in the direction of the sun.
4. Change **Angular Distance** between 0 and 0.53.

On an unchanged build, the shadow of the wall almost disappears at 0.53. With the fix, it stays dark.
