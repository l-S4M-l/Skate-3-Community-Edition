# SPDX-License-Identifier: GPL-3.0-only
"""Packaging: the map add-on's scale skater, skate3_map_tools/data/skater.blend (ignored, never committed): the male of the cosmetic
kit's data/skaters.blend as one still mesh at real size. tools/blender/build_cosmetic_kit.ps1 runs it:

    blender -b --factory-startup --python build_map_skater.py -- SKATERS.blend OUT.blend"""
import os
import sys

import bpy

NAME = "S3 Male Skater"

source, out = (os.path.abspath(p) for p in sys.argv[sys.argv.index("--") + 1:][:2])
bpy.ops.wm.read_factory_settings(use_empty=True)
with bpy.data.libraries.load(source, link=False) as (_src, dst):
    dst.collections = [NAME]
parts = [o for o in dst.collections[0].all_objects if o.type == "MESH"]
for o in parts:
    bpy.context.scene.collection.objects.link(o)
    o.hide_select = False
    o.modifiers.clear()
    o.vertex_groups.clear()
    placed = o.matrix_world.copy()
    o.parent = None
    o.matrix_world = placed
    o.select_set(True)
bpy.context.view_layer.objects.active = parts[0]
bpy.ops.object.join()
skater = bpy.context.object
bpy.ops.object.transform_apply()
for block in [skater, skater.data]:
    block.name = NAME
    for key in list(block.keys()):
        del block[key]
for material in skater.data.materials:
    material.name = material.name.replace("Skeleton ", "")
bpy.data.collections.remove(dst.collections[0])
bpy.data.orphans_purge(do_recursive=True)
os.makedirs(os.path.dirname(out), exist_ok=True)
bpy.ops.wm.save_as_mainfile(filepath=out, compress=True)
print("MAP SKATER -> %s: %d points, %.2f m tall" % (out, len(skater.data.vertices), skater.dimensions.z))
