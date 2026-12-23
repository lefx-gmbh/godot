# A loaded Node3D shows its rotation in its own rotation order

Branch: [`fix/node3d-rotation-order-load`](https://github.com/lefx-gmbh/godot/tree/fix/node3d-rotation-order-load), on top of Godot `master`. It is in `fixes/master`, `fixes/4.8` and `fixes/4.7`.

## Problem

A scene has a Node3D with a rotation order other than the default YXZ, and the node is rotated. After the scene loads, the node is drawn in the right pose and its animations play correctly. But the `rotation` property, in the inspector and from `get_rotation()`, shows angles in the YXZ order, not in the node's own order. When you then edit one rotation component, or change the scale, the node jumps to a wrong pose.

The same happens in a script that sets `transform` and then `rotation_order`.

## Cause and fix

A scene file stores `transform` and `rotation_order`, but not `rotation`. The load sets `transform` first. That marks the cached rotation angles as out of date. Then the load sets `rotation_order`. This setter filled the cache from the transform before it stored the new order, so the cache got angles in the old order and was marked as up to date. Later reads and edits used these angles with the new order.

This started in 2022, when the Node3D transform code was refactored (Godot pull request #62396). Before that, the setter used the new order.

Now the setter leaves the cache marked as out of date in this case. The next read fills it in the new order. The transform does not change. File: `scene/3d/node_3d.cpp`.

## Measured

No Godot issue found. We measured the behavior itself with the test below: a Node3D saved to a text scene and loaded again, for each of the six rotation orders. On an unchanged build of Godot `master`, 15 of 54 checks fail: the rotation angles and the pose after an edit are wrong for every order except YXZ. On this fork all checks pass.

## Limits

None known. The other two cases of the setter, a node whose rotation was set last and a node with no out-of-date state, work as before.

## Cost

None measurable. The setter does less work than before in this case.

## Tests

`tests/scene/test_node_3d.cpp`, "[Node3D] Rotation order set after the transform". It saves and loads a Node3D for each rotation order and checks the rotation, the scale, an edit of one rotation component and a scale change. It fails on unchanged Godot `master` and passes on this fork.
