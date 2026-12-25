"""Six-layer exploded stack of the frozen r19 board (Blender --background --python src/identity/stackup-m2.py -- <layer png dir> <font> <out.png>).
Each plane carries the REAL copper artwork of one layer (kicad-cli pcb export svg, black-and-white, board area, from
integration/board/i4.kicad_pcb; done by src/identity/media-m2.sh). Order, use and dielectric values: DFM/FAB-NOTES.md §2
(proposed stack; the board house returns the actual one, gate B1). The vertical spacing is exaggerated for legibility and
is NOT to scale. Labels are typeset beside the image by src/identity/media-m2.sh (layer order top to bottom). CAD RENDER, not test evidence.
"""
import bpy, sys, math
from pathlib import Path
from mathutils import Vector
a = sys.argv[sys.argv.index('--') + 1:]
src, font, out = Path(a[0]), Path(a[1]), Path(a[2])
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
try: sc.render.engine = 'CYCLES'
except TypeError: pass
sc.cycles.samples = 160; sc.cycles.use_denoising = True
try:
    p = bpy.context.preferences.addons['cycles'].preferences; p.compute_device_type = 'METAL'; p.get_devices()
    for d in p.devices: d.use = True
    sc.cycles.device = 'GPU'
except Exception: pass
try: sc.view_settings.view_transform = 'AgX'; sc.view_settings.look = 'AgX - Medium High Contrast'
except Exception: pass
w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True
next(n for n in w.node_tree.nodes if n.type == 'BACKGROUND').inputs[0].default_value = (0.006, 0.0065, 0.0075, 1)
LAYERS = [('F.Cu', 'L1  F.Cu  signal · USB pairs · MDI', '35 µm', 'PP 0.11 mm'),
          ('In1.Cu', 'L2  In1.Cu  GND plane (GND_USB on the isolated island)', '17.5 µm', 'core 0.25 mm'),
          ('In2.Cu', 'L3  In2.Cu  VDD33 plane + signals', '17.5 µm', 'PP ≈ 0.71 mm'),
          ('In3.Cu', 'L4  In3.Cu  CAR5 / USB_ISO planes + signals', '17.5 µm', 'core 0.25 mm'),
          ('In4.Cu', 'L5  In4.Cu  GND plane', '17.5 µm', 'PP 0.11 mm'),
          ('B.Cu', 'L6  B.Cu  bottom signals (no parts) · ENIG mark on GND', '35 µm', None)]
GAP = 9.0; W, H = 60.0, 72.2
def bsdf(m): return next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
def layer_mat(png, outer):
    m = bpy.data.materials.new(png.stem); m.use_nodes = True; nt = m.node_tree; b = bsdf(m)
    tex = nt.nodes.new('ShaderNodeTexImage'); tex.image = bpy.data.images.load(str(png)); tex.image.colorspace_settings.name = 'Non-Color'
    inv = nt.nodes.new('ShaderNodeInvert'); nt.links.new(tex.outputs['Color'], inv.inputs['Color'])
    mix = nt.nodes.new('ShaderNodeMix'); mix.data_type = 'RGBA'
    nt.links.new(inv.outputs['Color'], mix.inputs['Factor'])
    mix.inputs['A'].default_value = (0.10, 0.09, 0.05, 1)                              # laminate between features
    mix.inputs['B'].default_value = (0.80, 0.52, 0.20, 1) if outer else (0.72, 0.30, 0.13, 1)   # ENIG on outer pads / bare copper inner
    nt.links.new(mix.outputs['Result'], b.inputs['Base Color']); nt.links.new(inv.outputs['Color'], b.inputs['Metallic'])
    b.inputs['Roughness'].default_value = .3
    try: m.surface_render_method = 'BLENDED'
    except Exception: pass
    alpha = nt.nodes.new('ShaderNodeMath'); alpha.operation = 'MAXIMUM'; alpha.inputs[1].default_value = 0.55
    nt.links.new(inv.outputs['Color'], alpha.inputs[0]); nt.links.new(alpha.outputs[0], b.inputs['Alpha'])
    return m
fnt = bpy.data.fonts.load(str(font))
def text(s, loc, size, rgb=(0.85, 0.85, 0.85)):
    cu = bpy.data.curves.new('t', 'FONT'); cu.body = s; cu.font = fnt; cu.size = size
    o = bpy.data.objects.new('t', cu); sc.collection.objects.link(o); o.location = loc
    m = bpy.data.materials.new('tm'); m.use_nodes = True; b = bsdf(m); b.inputs['Base Color'].default_value = (*rgb, 1)
    for k in ('Emission Color', 'Emission'):
        if k in b.inputs: b.inputs[k].default_value = (*rgb, 1); break
    b.inputs['Emission Strength'].default_value = 1.2; o.data.materials.append(m); return o
labels = []
for i, (name, label, cu_t, diel) in enumerate(LAYERS):
    z = (len(LAYERS) - 1 - i) * GAP
    bpy.ops.mesh.primitive_plane_add(size=1, location=(0, 0, z)); pl = bpy.context.object; pl.scale = (W, H, 1)
    pl.data.materials.append(layer_mat(src / f'{name}.png', name in ('F.Cu', 'B.Cu')))
cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); sc.collection.objects.link(cam); sc.camera = cam
cam.location = (-75, -215, 190); tgt = Vector((40, 4, 16)); cam.rotation_euler = (tgt - cam.location).to_track_quat('-Z', 'Y').to_euler()
cam.data.lens = 50; cam.data.clip_end = 5000
for t in labels: t.rotation_euler = cam.rotation_euler
for nm, loc, e in (('k', (-120, -140, 220), 1.8e6), ('f', (160, -60, 120), 6e5), ('t', (0, 40, 260), 6e5)):
    l = bpy.data.lights.new(nm, 'AREA'); l.energy = e; l.size = 200; o = bpy.data.objects.new(nm, l); o.location = loc; sc.collection.objects.link(o)
    o.rotation_euler = (Vector((0, 0, 20)) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
sc.render.resolution_x, sc.render.resolution_y = 2400, 1600; sc.render.filepath = str(out); bpy.ops.render.render(write_still=True); print('rendered stack')
