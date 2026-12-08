#!/usr/bin/env python3
"""Export real framebuffer readbacks. Only crop/encode, no synthetic drawing."""
from pathlib import Path
from PIL import Image, ImageChops
import sys, json
src, dst = map(Path,sys.argv[1:3]); dst.mkdir(parents=True,exist_ok=True)
bg=(38,35,52)
names=sorted({p.stem.rsplit('-',1)[0] for p in src.glob('*.ppm')})
report=[]
for name in names:
    paths=sorted(src.glob(f'{name}-*.ppm')); frames=[Image.open(p).convert('RGB') for p in paths]
    w,h=frames[0].size; base=Image.new('RGB',(w,h),bg)
    boxes=[ImageChops.difference(im,base).getbbox() for im in frames]
    boxes=[b for b in boxes if b]; assert boxes and all(im.getpixel((0,0))==bg for im in frames)
    # Crop all frames identically, leaving ample space. No changes to pixels.
    pad_x,pad_y=(30,24) if name=='kitchen' else (40,40)
    box=(max(0,min(b[0] for b in boxes)-pad_x),max(0,min(b[1] for b in boxes)-pad_y),min(w,max(b[2] for b in boxes)+pad_x),min(h,max(b[3] for b in boxes)+pad_y))
    frames=[im.crop(box) for im in frames]; poster={'progress':12,'kitchen':12,'textinput':18}.get(name,0)
    frames[poster].save(dst/f'{name}.png')
    if len(frames)>1:
        # Learn one palette across the animation to avoid frame-dependent flicker.
        samples=[im.resize((min(384,im.width),min(192,im.height)),Image.Resampling.NEAREST) for im in frames[::max(1,len(frames)//12)]]
        sample=Image.new('RGB',(max(im.width for im in samples),sum(im.height for im in samples)),bg); y=0
        for im in samples:sample.paste(im,(0,y));y+=im.height
        palette=sample.quantize(colors=256,method=Image.Quantize.MEDIANCUT,dither=Image.Dither.NONE)
        # Preserve exact background color in the shared palette.
        pal=palette.getpalette();pal += list(bg)*((768-len(pal))//3);nearest=min(range(256),key=lambda i:sum((pal[3*i+j]-bg[j])**2 for j in range(3)));pal[3*nearest:3*nearest+3]=list(bg);palette.putpalette(pal)
        q=[im.quantize(palette=palette,dither=Image.Dither.NONE) for im in frames]
        q[0].save(dst/f'{name}.gif',save_all=True,append_images=q[1:],duration=100,loop=0,disposal=2,optimize=False)
        with Image.open(dst/f'{name}.gif') as g:
            duration=0
            for i in range(g.n_frames):g.seek(i);duration+=g.info['duration']
            assert duration==100*len(frames),(name,duration,len(frames))
        if name=='kitchen':frames[0].save(dst/'kitchen.apng',format='PNG',save_all=True,append_images=frames[1:],duration=100,loop=0)
    report.append({'component':name,'frames':len(frames),'duration_ms':100*len(frames),'width':frames[0].width,'height':frames[0].height,'background':'#262334'})
(dst/'captures.json').write_text(json.dumps(report,indent=2)+'\n')
print(f'{len(report)} specimens, {sum(r["frames"] for r in report)} captured frames')
