# LEFX Godot Fixes Fork

This repository is a fork of the [Godot Engine](https://github.com/godotengine/godot) that holds bug fixes. Each fix removes one cause that is behind a group of open Godot issues. The fork follows Godot `master` and the current stable release, and adds only these fixes.

This fork is not official. The Godot Foundation and the Godot maintainers do not make it, review it or support it. For the engine itself, use [godotengine/godot](https://github.com/godotengine/godot).

## AI use

AI substantially contributes to most fixes/changes in this fork. We use several AI agents and models, from frontier providers and on our own hardware. They do the analysis, write the fixes and write the tests. Other agents and models then review that work and check it a second time.

A person at LEFX chooses each problem, directs the work, draws up the concepts and makes the decisions. Afterwards we review the code and check the results in the editor.

Every fix comes with tests, or with steps to check it by hand where the code needs the running editor. Every claim below has a measurement behind it. Read the code and the tests before you rely on a fix.

## Not for upstream

The Godot [contribution rules](https://contributing.godotengine.org/en/latest/development/contribution_rules.html) do not accept AI-written code. We respect that rule. For that reason:

- Do not open pull requests to Godot with code from this fork.
- Do not report a bug to Godot that comes from a build of this fork. First do a check with an official build.

Discussion about this fork belongs here, not on the Godot issue tracker.

## Branches

| Branch | Content | Status |
| --- | --- | --- |
| `fixes/master` | Godot `master` with all fixes | Available |
| `fixes/4.8` | Godot `4.8-stable` with all fixes | Available |
| `fixes/4.7` | Godot `4.7.2-stable` with most fixes. The pages say which. | Available |
| `fix/<topic>` | One fix, on top of Godot `master` or of the fix branch it needs. Its page says which. | Available |
| `master`, `4.8`, `4.7` | Unchanged copies of Godot `master`, `4.8` and `4.7` | Available |

Branches without a prefix hold Godot as it is. Our releases have tags such as `4.7.2-stable-fixes.1`. We do not change the Godot tags, such as `4.7.2-stable`.

We bring `fixes/master` up to date with Godot about once a week. A stable branch such as `fixes/4.7` moves only from one stable release to the next, for example from 4.7.2 to 4.7.3. A fix has a place on a branch only when its tests pass there.

## Fixes

Each fix has a page with the problem, the cause, the Godot issues we measured, and its limits.

| Fix | Godot issues measured | Branch |
| --- | --- | --- |
| [Inherited scenes keep up with their base scene](fix-inherited-scenes.md) | #41492, #43032, #57089, #28090, #94912 | `fix/stale-base-scene-state`, `fix/editor-reload-base-chain` |
| [A cleared Node reference stays cleared](fix-clear-node-reference.md) | #92879 | `fix/clear-node-reference` |
| [An exported value survives a change of its type](fix-exported-type-change.md) | #46103 | `fix/exported-type-change` |
| [Exported packed arrays keep their values](fix-exported-packed-array-default.md) | #124452, #77133 | `fix/exported-packed-array-default` |
| [The export does not reuse outdated files](fix-export-cache-outdated-files.md) | #72711 | `fix/export-cache-outdated-files` |
| [A script reload keeps live objects valid](fix-script-reload-live-instances.md) | #119057 | `fix/script-reload-live-instances` |
| [Node references survive Save Branch as Scene](fix-save-branch-references.md) | #84016 | `fix/save-branch-references` |
| [Duplicating a node keeps every property marked ALWAYS_DUPLICATE](fix-duplicate-always-flag.md) | #82819 | `fix/duplicate-always-flag` |
| [`.import` files of 3D scenes stay small](fix-import-slice-bloat.md) | #68936 | `fix/import-slice-bloat` |
| [New resources get new IDs after a save](fix-unique-id-reseed.md) | #112332 | `fix/unique-id-reseed` |
| [A post-import script's changes reach animations saved to file](fix-post-import-animation-save.md) | #85738 | `fix/post-import-animation-save` |
| [Sub-resource IDs stay the same from the first save on](fix-sub-id-stable.md) | #120131 | `fix/sub-id-stable` |
| [Saving a scene does not write loaded `.tres` files again](fix-text-resource-edited-on-load.md) | none found | `fix/text-resource-edited-on-load` |
| [Edits are saved after a resource file changed on disk](fix-lost-edit-after-reload.md) | #92845 | `fix/lost-edit-after-reload` |
| [Pasted nodes keep their children inside an editable instance](fix-paste-editable-owner.md) | #115894 | `fix/paste-editable-owner` |
| [A duplicated node's connections are not locked](fix-duplicate-inherited-flag.md) | #117415 | `fix/duplicate-inherited-flag` |
| [Make Unique (Recursive) makes nested resources unique](fix-make-unique-recursive.md) | #94646, #111130 | `fix/make-unique-recursive` |
| [A node added under an editable instance keeps its place](fix-editable-child-order.md) | #99452 | `fix/editable-child-order` |
| [Detach Script keeps the values of a custom type](fix-detach-script-values.md) | #120143 | `fix/detach-script-values` |
| [A NodePath to a property survives moving its node](fix-nodepath-subnames.md) | #122468 | `fix/nodepath-subnames` |
| [FBX import respects `animation/import=false`](fix-fbx-animation-import-option.md) | none found | `fix/fbx-animation-import-option` |
| [FBX files loaded at run time keep their external images](fix-fbx-external-images.md) | none found | `fix/fbx-external-images` |
| [Baked lightmaps keep light out of closed corners](fix-lightmap-leaks-seams.md) | #117468 | `fix/lightmap-leaks-seams` |
| [Directional lightmaps get the full bounce light](fix-lightmap-sh-bounce.md) | none found | `fix/lightmap-sh-bounce` |
| [Soft sun shadows stay dark when the sun is low](fix-directional-soft-shadow-leak.md) | #63610 | `fix/directional-soft-shadow-leak` |
| [Compatibility: multiply-blended materials are not scaled by exposure](fix-compat-multiply-exposure.md) | none found | `fix/compat-multiply-exposure` |
| [Compatibility: sky light keeps its HDR values](fix-compat-sky-radiance-hdr.md) | none found | `fix/compat-sky-radiance-hdr` |
| [Compatibility: reflection probes render without exposure and stale shadows](fix-compat-probe-capture.md) | none found | `fix/compat-probe-capture` |
| [Compatibility: sky ambient light comes from the right direction](fix-compat-sky-ambient-direction.md) | none found | `fix/compat-sky-ambient-direction` |
| [Compatibility: rough reflections are smooth and bright](fix-compat-rough-reflection.md) | none found | `fix/compat-rough-reflection` |
| [Compatibility: the image does not freeze when post effects turn off with MSAA](fix-compat-msaa-frozen-output.md) | none found | `fix/compat-msaa-frozen-output` |
| [A loaded Node3D shows its rotation in its own rotation order](fix-node3d-rotation-order-load.md) | none found | `fix/node3d-rotation-order-load` |
| [Animation slices keep Bezier, method, audio and animation tracks](fix-import-slices-keep-tracks.md) | none found | `fix/import-slices-keep-tracks` |
| [Texture import does not hang on computers with few CPU cores](fix-betsy-own-thread.md) | #114121 | `fix/betsy-own-thread` |
| [The first import does not hang with `cache_gpu_compressor` turned off](fix-betsy-free-device.md) | none found | `fix/betsy-free-device` |
| [The editor does not abort while it generates script documentation](fix-editor-help-thread-race.md) | #123273, #124594 | `fix/editor-help-thread-race` |
| [Compatibility: several views in one frame do not mix up their lights](fix-compat-lights-other-views.md) | #105971, #116317, #123771, #123050 | `fix/compat-lights-other-views` |
| [Several views in one frame do not mix up lights, decals and probes (Mobile), or decals (Compatibility)](fix-mobile-and-decals-other-views.md) | #105971, #116317, #123771 | `fix/mobile-and-decals-other-views` |
| [Compatibility: reflection probes with Update Always are not black](fix-compat-probe-update-always.md) | #104041 | `fix/compat-probe-update-always` |
| [Compatibility: GPU texture compression does not crash the main thread](fix-local-rendering-device-singleton.md) | #123127 | `fix/local-rendering-device-singleton` |
| [Web: export templates build from a long path on Windows](fix-web-link-response-file.md) | none found | `fix/web-link-response-file` |

We list a Godot issue only when we rebuilt it and it fails on an unchanged build of the same commit. Other reports can describe the same symptoms. We make no claim about them. #114121 is a special case. We rebuilt the blocked state that a comment there describes, with a test. We did not have the project from the report. For 4.7 we ran the test on `fixes/4.7` with the affected files of `4.7.2-stable`. #123273 and #124594 are special cases too. We forced the same two aborts with test delays in the engine. We did not have the projects from the reports. #123127 is also a special case. We got a crash with the same calls on the unchanged Godot `master`, but on Windows and at the first import of our own project. The report is from Linux and changes the import settings of textures in an open project. We did not repeat its steps. The issue about soft sun shadows is a special case too. We rebuilt it from its text, with our own scenes. We did not have the scenes from the first report. We compared it with this fork without the fix, which has the same Forward+ shaders as Godot. For #72711, we also used this fork without the fix in place of the unchanged Godot `master`. It has the same export code. #119057 is a special case too. We rebuilt it from its text. The official 4.7.2 build crashes. Godot 4.8 and `master` have a newer reload code, and the exact script from the report does not fail there. With one more variable, `var speed := 5.0`, they ignore its default value and give 0.0. We measured this on this fork without the fix. It has the same reload code as Godot. For the four issues about lights of other views in Compatibility, we ran the projects from the reports on the official 4.7.2 build. For `master`, we used Godot `master` with only one other fix, which does not touch lights. We changed the projects of #116317 and #123771 from Mobile to Compatibility. For the fix in Mobile, we ran #105971, #116317 and #123771 in the Mobile renderer. For `master`, we used Godot `master` with only one other fix there, which does not touch the renderers. For #92845, we ran the project from the report. For `master`, we used Godot `master` with only a fix for the renderers. The project of #104041 has no camera, no light and no sky. We added them. For `master`, we used Godot `master` with only the fix for lights of other views.

We measured the issues on Godot `master`. We measured them again on `4.7.2-stable` for the fixes in `fixes/4.7`. Apart from the special cases above, each of those issues fails on the unchanged 4.7.2 build and passes on `fixes/4.7`. The fix for light in closed corners of baked lightmaps is not in `fixes/4.7` yet. The frozen output fix is not needed there, because 4.7.2 does not have its cause.

On `fixes/4.8` the automated tests of all fixes pass. We did not measure the issues again on `4.8-stable`.

## Build

Use the official [compiling instructions](https://docs.godotengine.org/en/latest/contributing/development/compiling/index.html). Before you build, check out the branch you want:

    git clone https://github.com/lefx-gmbh/godot.git
    cd godot
    git checkout fixes/master

For the current stable release, check out `fixes/4.8` instead. For Godot 4.7, check out `fixes/4.7`.

## Report a problem

We will open the issue tracker on this repository soon. When it is open, tell us the branch, the commit and the steps that cause the problem. If you can, attach a small project that shows it.

## License

Godot is available under the MIT license. See [LICENSE.txt](LICENSE.txt) and [COPYRIGHT.txt](COPYRIGHT.txt). The changes in this fork use the same license. LEFX is not affiliated with or endorsed by the Godot Foundation. LEFX uses the GODOT® name under a permissive license, only to say which engine this fork changes. This fork does not use the Godot logo.
