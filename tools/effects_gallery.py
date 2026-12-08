#!/usr/bin/env python3
"""Build a coverage atlas from a local font and replay the C effects gallery.
Requires Pillow; no font or generated atlas is bundled. No Python in runtime.
"""
import argparse
import pathlib
import subprocess
import tempfile
from PIL import Image, ImageDraw, ImageFont
p = argparse.ArgumentParser()
p.add_argument('executable', type=pathlib.Path)
p.add_argument('font', type=pathlib.Path)
p.add_argument('output', type=pathlib.Path)
p.add_argument('--frames', type=int, default=16)
a = p.parse_args()
assert 1 <= a.frames <= 120
font = ImageFont.truetype(str(a.font), 20)
with tempfile.TemporaryDirectory() as tmp:
    d = pathlib.Path(tmp)
    masks = bytearray()
    for cp in range(32,127):
        im = Image.new('L', (13,22))
        ImageDraw.Draw(im).text((6.5,10.5),chr(cp),font=font,fill=255,anchor='mm')
        masks.extend(im.tobytes())
    atlas = d/'atlas.raw'; atlas.write_bytes(masks)
    frames = []
    for i in range(a.frames):
        path = d/'frame.ppm'
        subprocess.run([str(a.executable.resolve()),str(atlas),str(i*4800//a.frames),str(path)],check=True)
        with Image.open(path) as im:
            frames.append(im.copy().convert('RGB'))
    a.output.parent.mkdir(parents=True,exist_ok=True)
    frames[0].save(a.output.with_suffix('.png'))
    if len(frames)>1:
        frames[0].save(a.output.with_suffix('.gif'),save_all=True,append_images=frames[1:],duration=4800//a.frames,loop=0,disposal=2)
