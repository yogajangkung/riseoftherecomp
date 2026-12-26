#!/usr/bin/env python3
"""The RotTR port's launcher icon: an original explorer in profile, drawn here.

    tools/rottr_icon.py preview.html   writes the Android layers and a preview page
"""
import sys,os
def lin(x0,y0,x1,y1,a,b): return ('linear',x0,y0,x1,y1,a,b)
def rad(x,y,r,a,b): return ('radial',x,y,r,a,b)
BG=[ (lin(54,0,54,108,'#17324A','#0A1420'),'M0,0H108V108H0Z'),
 (rad(66,42,30,'#FFE3A8','#F0A24B'),'M92,44A28,28 0 1 1 36,44A28,28 0 1 1 92,44Z'),
 ('#24506B','M0,78L16,60L26,69L40,52L54,68L70,56L84,70L95,60L108,74V108H0Z'),
 ('#E8F1F5','M40,52L46.5,59.4L42.5,58.2L40,61.5L37,58.4L33.6,59.8Z M70,56L76.6,62.6L72,61.6L69.4,64.4L66.4,59Z M16,60L20.6,64.2L16.6,64L13.8,66.4L11.4,65.2Z'),
 ('#122B3E','M0,90L20,80L44,86L70,79L108,90V108H0Z') ]
SKIN='#E3A878'; SH='#C98558'; HAIR='#6B2A1E'; HI='#9C4630'; SC='#2FA38F'; SCD='#1F7A6C'
FG=[
 # scarf tail in the wind
 (SCD,'M45,72C36,69 30,74 21,70C25,75 24,78 19,81C29,83 37,80 46,80Z'),
 # back hair, short and wind-blown
 (HAIR,'M62,28.6C58,23.6 50,22.4 43.6,25.4C35.8,29 32,36.4 32,45C31,52 27,57 22,59C27,61 32,60 35,58C33,63 30,65 27,66C34,69 42,68 47,65L58,50L62,36Z'),
 # neck
 (SH,'M43,56L59,60C57.5,66 58,72 60,78L41,80Z'),
 # face in profile, looking right
 (SKIN,'M56,28C62,29.5 66,34 66.6,40C66.8,42.2 66.3,43.4 66.8,44.8C67.8,47.4 70.4,50 71.6,52.2C72.2,53.4 71.2,54.2 68.6,54.3C68.3,55.3 69.6,56 69.9,57.1C70.1,58 69.2,58.3 68.4,58.6C69.2,59 69.5,59.7 69,60.6C68.6,61.4 67.6,61.8 67.7,62.8C67.8,64 68.6,65 67.6,67C66.4,69.4 63,69.6 59.4,68.4C54,66.6 49.4,63 47.6,58L46,40Z'),
 # shade under the cheek and jaw
 (SH,'M47.6,58C49.4,63 54,66.6 59.4,68.4C61.6,69.1 63.8,69.3 65.4,68.7C60,67 54.5,62.5 52.4,55Z'),
 ('#EDBB8E','M60,50C62.5,49.6 65,50.6 66,52.4C64,53.6 61,53.2 60,50Z'),
 # lips, eye, brow
 ('#A8483C','M69.9,57.1C70.1,58 69.2,58.3 68.4,58.6C69.2,59 69.5,59.7 69,60.6C67.4,60.6 65.8,59.8 64.8,58.7C66.4,58.2 68.2,57.2 69.9,57.1Z'),
 ('#FFFFFF','M59.4,46.6C61,44.6 63.6,44.2 65,44.8C65.2,46.2 64.8,47.4 64.2,48C62.6,48.2 60.8,47.8 59.4,46.6Z'),
 ('#1F5B4F','M62.6,44.6C63.6,44.4 64.4,44.5 65,44.8C65.2,46.2 64.8,47.4 64.2,48C63.4,48 62.7,47.4 62.5,46.4Z'),
 ('#2A120E','M58,46.8C60,43.8 63.4,43 65.6,43.9L65.2,45.2C63.2,44.6 60.8,45.2 59.4,46.8Z M58.4,41C60.6,38.8 63.6,38.6 66,40L65.8,41.4C63.4,40.4 60.8,40.6 58.8,41.9Z'),
 # front hair: a swept fringe over the temple, ear side
 (HAIR,'M60,29C54,24 44,25 39,32C34,40 37,52 42,60C46,63 51,62 53,58C50.4,54 50.6,50 52.6,46C54.4,42 55.4,39 55.6,36C57.6,37.6 61,37.6 64.4,35.2C63.8,32.6 62,30.4 60,29Z'),
 (HI,'M57,28C49,26 42,31 41,39C44,33 50,30 57,28Z M42,46C42.4,52 45,57 49,59.6C46.6,55 45.6,51 46,46C45,45 43,45 42,46Z'),
 # goggles pushed up on the forehead
 ('#2B2F36','M36.4,36.6L58.4,29.2L59.8,33L36,40.8Z'),
 ('#C9862F','M56,27.2C60,25.4 65,27 66.6,30.4C67.8,33.2 66.8,36 64,36.8C60.4,37.6 57.4,35.8 56,32.4C55.2,30.4 55,28.4 56,27.2Z'),
 ('#7FD3E6','M59.2,28.8C61.8,27.8 64.4,29 65.3,31.2C66,33.2 65.2,34.8 63.4,35.2C61,35.6 59,34.2 58.2,32C57.7,30.6 58,29.4 59.2,28.8Z'),
 ('#E9FBFF','M60.4,29.6C61.8,29.2 63,29.6 63.8,30.5L60.2,32.8C59.6,31.6 59.6,30.2 60.4,29.6Z'),
 # scarf
 (SC,'M39,68C46,71 55,71.6 62,69.6C65,72 65,76 62.4,79C58,84 44,85 37.6,81C35.4,77 36,71 39,68Z'),
 (SCD,'M38,74C46,77.4 56,77.6 64,74.4C63.8,76 63.4,77.6 62.4,79C54,81.6 44,81.4 37,78.4C37,76.8 37.4,75.2 38,74Z') ]
def svg_fill(f,defs):
    if isinstance(f,str): return f
    i=f'g{len(defs)}'
    if f[0]=='linear': defs.append(f'<linearGradient id="{i}" gradientUnits="userSpaceOnUse" x1="{f[1]}" y1="{f[2]}" x2="{f[3]}" y2="{f[4]}"><stop offset="0" stop-color="{f[5]}"/><stop offset="1" stop-color="{f[6]}"/></linearGradient>')
    else: defs.append(f'<radialGradient id="{i}" gradientUnits="userSpaceOnUse" cx="{f[1]}" cy="{f[2]}" r="{f[3]}"><stop offset="0" stop-color="{f[4]}"/><stop offset="1" stop-color="{f[5]}"/></radialGradient>')
    return f'url(#{i})'
def svg(size,clip):
    defs=[]; body=''.join(f'<path fill="{svg_fill(f,defs)}" d="{d}"/>' for f,d in BG+FG)
    c={'circle':'<circle cx="54" cy="54" r="36"/>','square':'<rect x="18" y="18" width="72" height="72" rx="17"/>'}[clip]
    return f'<svg width="{size}" height="{size}" viewBox="18 18 72 72" xmlns="http://www.w3.org/2000/svg"><defs>{"".join(defs)}<clipPath id="c{clip}">{c}</clipPath></defs><g clip-path="url(#c{clip})">{body}</g></svg>'
if __name__=='__main__':
    h='<body style="margin:0;background:#dfe3e8;display:flex;gap:24px;align-items:center;padding:24px">'+svg(420,'square')+svg(420,'circle')+svg(96,'circle')+svg(48,'circle')
    if len(sys.argv)>1: open(sys.argv[1],'w').write(h)
    # --- Android layers
    out=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','android','app','src','rottr','res','drawable')
    if out:
        def p(f,d,a=None):
            al=f'\n        android:fillAlpha="{a}"' if a else ''
            if isinstance(f,str): return f'    <path\n        android:fillColor="{f}"{al}\n        android:pathData="{d}" />\n'
            if f[0]=='linear': g=f'android:type="linear" android:startX="{f[1]}" android:startY="{f[2]}" android:endX="{f[3]}" android:endY="{f[4]}"'
            else: g=f'android:type="radial" android:centerX="{f[1]}" android:centerY="{f[2]}" android:gradientRadius="{f[3]}"'
            return f'    <path android:pathData="{d}">\n        <aapt:attr name="android:fillColor">\n            <gradient {g}\n                android:startColor="{f[-2]}" android:endColor="{f[-1]}" />\n        </aapt:attr>\n    </path>\n'
        def v(c,b): return f'<?xml version="1.0" encoding="utf-8"?>\n<!-- {c} Written by tools/rottr_icon.py: change the script and run it again, not this file. -->\n<vector xmlns:android="http://schemas.android.com/apk/res/android"\n    xmlns:aapt="http://schemas.android.com/aapt"\n    android:width="108dp"\n    android:height="108dp"\n    android:viewportWidth="108"\n    android:viewportHeight="108">\n{b}</vector>\n'
        os.makedirs(out,exist_ok=True)
        W='#FFFFFFFF'
        for n,c,b in (('background','Low sun over snowy peaks.',''.join(p(f,d) for f,d in BG)),
                      ('foreground','An original explorer in profile: snow goggles, red hair, a scarf.',''.join(p(f,d) for f,d in FG)),
                      ('monochrome','The explorer in one colour, for themed icons.',''.join(p(W,d,a) for d,a in ((FG[1][1],1),(FG[3][1],.55),(FG[10][1],1),(FG[13][1],1),(FG[15][1],.8))))):
            open(f'{out}/ic_launcher_{n}.xml','w').write(v(c,b))
