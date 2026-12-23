# Animation slices keep Bezier, method, audio and animation tracks

Branch: [`fix/import-slices-keep-tracks`](https://github.com/lefx-gmbh/godot/tree/fix/import-slices-keep-tracks), on top of Godot `master`. It is in `fixes/master`, `fixes/4.8` and `fixes/4.7`.

## Problem

The scene importer can cut one imported animation into several, with the **Slices** options of an animation in the advanced import dialog. Each slice kept the keys of its value and transform tracks. Its Bezier, method, audio and animation tracks were there, but empty.

The **Root Scale** option has a second gap. It scaled the 3D position tracks, but not Bezier tracks that move `position:x`, `position:y` or `position:z` of a Node3D.

The glTF and FBX importers of Godot do not make these track types. You get them from a custom importer or from an import plugin that adds tracks before the slices are made.

## Cause and fix

The slicer copied keys only for value and transform tracks. For every other type it made a track with no keys. The root scale code handled only 3D position tracks.

Now the slicer handles the other types too:

- Bezier tracks: a curve segment that a slice end cuts is split exactly at that point, so the slice plays the same curve.
- Method, audio and animation tracks: a slice copies the keys from its start up to, but not including, its end. A key exactly at a cut goes to the next slice, so a looping slice does not fire it twice. The last slice of the source, decided in whole frames, also keeps the keys up to the source length. A sound that started before a slice and still plays at its start continues in the slice, at the point where a seek would play it.

The root scale now also scales Bezier position tracks: the key values and the handle heights. It does this only when the track moves a Node3D, under every AnimationPlayer that holds the animation. If the same track moves a Node3D under one player and another node type under another, the track is not scaled, and the importer prints a warning.

Files: `editor/import/3d/resource_importer_scene.cpp`, `editor/import/3d/resource_importer_scene.h`.

## Measured

No Godot issue found. We measured the behavior itself: an import plugin adds a value, Bezier, method, audio and animation track to a glTF animation, and the import cuts it into two slices. A custom importer adds a Bezier `position:x` track to a second file, imported with root scale 2. On an unchanged build of Godot `master`, the Bezier, method, audio and animation tracks of both slices have no keys, and the Bezier position track keeps its unscaled values. On this fork each slice has the keys of its time range, and the Bezier values are doubled.

## Limits

- Only the last sound that starts before a slice can carry into it. An older long sound that still overlaps the slice start is dropped.
- A looping sound that carries into a slice starts where a seek in the source would start it. This can differ from the phase of uninterrupted playback.
- An animation clip that runs at the slice start is silent until its next key. An animation key holds no start offset, so the clip cannot resume.
- Value tracks on `position` are not scaled by the root scale, as before.

## Cost

None measurable for animations without these track types. For each Bezier, method, audio and animation track, a slice now copies its keys once.

## Tests

`tests/scene/test_resource_importer_scene.cpp`: "Slices keep method, audio and animation keys", "Slices keep event keys at the source end", "Slices keep Bezier tracks", and "Root scale scales Bezier position tracks of Node3D nodes". They fail on unchanged Godot `master` and pass on this fork.
