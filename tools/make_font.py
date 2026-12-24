"""Makes assets/ui.bin: the letters and small icons of the menu, as one picture with 8 bit alpha.

    python -I tools/make_font.py [path to chrome]

The letters are Oxanium (SIL Open Font License 1.1), drawn by headless Chrome from Google Fonts. Only needed when a size or an icon changes.
"""
import base64, json, re, struct, subprocess, sys, tempfile
from pathlib import Path
import numpy as np
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import png
CHROME = sys.argv[1] if len(sys.argv) > 1 else 'C:/Program Files/Google/Chrome/Application/chrome.exe'
FONTS = [(600, 17), (600, 20), (700, 20), (700, 23), (700, 28), (800, 42)]      # order = enum Font in source/ui.hpp
W, H = 1024, 1024
ICONS = {                                                                       # 24 x 24 drawings, order = enum Icon
    'tick': 'M5 12.5l4.5 4.5L19 7.5', 'cross': 'M6 6l12 12M18 6L6 18',
    'puzzle': 'M9 4a2 2 0 0 1 4 0v2h4a1 1 0 0 1 1 1v4h1a2 2 0 0 1 0 4.4h-1V19a1 1 0 0 1-1 1h-4v-1.2a2 2 0 0 0-4 0V20H5a1 1 0 0 1-1-1v-4h1.2a2 2 0 0 0 0-4H4V7a1 1 0 0 1 1-1h4z',
    'restart': 'M20 11a8 8 0 1 0-2.3 6.2M20 4v7h-7', 'down': 'M12 3v12M7 10.5l5 5 5-5M4 20h16', 'alert': 'M12 3.5L2.5 20h19zM12 10v4.5M12 17.2v.3',
    'gear': 'M12 8.5a3.5 3.5 0 1 0 0 7 3.5 3.5 0 0 0 0-7zM12 2.5v3M12 18.5v3M2.5 12h3M18.5 12h3M5.3 5.3l2.1 2.1M16.6 16.6l2.1 2.1M18.7 5.3l-2.1 2.1M7.4 16.6l-2.1 2.1',
    'map': 'M3 6.5l6-2.5 6 2.5 6-2.5v13.5l-6 2.5-6-2.5-6 2.5zM9 4v13.5M15 6.5V20', 'shirt': 'M8.5 3.5L3 6.5l1.8 5 2.7-1V20.5h9V10.5l2.7 1 1.8-5-5.5-3a3.5 3.5 0 0 1-7 0z',
    'store': 'M4 10v9.5h16V10M3 9.5l2-5.5h14l2 5.5a3 3 0 0 1-6 0 3 3 0 0 1-6 0 3 3 0 0 1-6 0zM10 19.5V15h4v4.5'}
SIZES = [24, 40]
JS = '''
document.fonts.ready.then(async()=>{ const F=%s, I=%s, S=%s, W=%d, H=%d;
for(const [w,s] of F) await document.fonts.load(w+' '+s+'px Oxanium','Aé');
const c=document.createElement('canvas'); c.width=W; c.height=H; const g=c.getContext('2d'); g.textBaseline='alphabetic'; g.fillStyle='#fff'; g.strokeStyle='#fff'; g.lineCap='round'; g.lineJoin='round';
let x=1,y=1,row=0; const out={fonts:[],icons:[]};
const place=(w,h)=>{ if(x+w+1>W){x=1;y+=row+1;row=0} const p=[x,y]; x+=w+1; row=Math.max(row,h); return p };
for(const [w,s] of F){ g.font=w+' '+s+'px Oxanium'; const m=g.measureText('Hgp'); const gl=[];
 for(let i=32;i<256;i++){ if(i>126&&i<161) continue; const t=String.fromCharCode(i), q=g.measureText(t);
  const l=Math.ceil(q.actualBoundingBoxLeft)+1,r=Math.ceil(q.actualBoundingBoxRight)+1,a=Math.ceil(q.actualBoundingBoxAscent)+1,d=Math.ceil(q.actualBoundingBoxDescent)+1;
  const bw=l+r,bh=a+d; const [px,py]=place(bw,bh); g.fillText(t,px+l,py+a); gl.push([i,px,py,bw,bh,-l,-a,Math.round(q.width*64)]) }
 out.fonts.push({size:s,asc:Math.ceil(m.fontBoundingBoxAscent),desc:Math.ceil(m.fontBoundingBoxDescent),glyphs:gl,ok:document.fonts.check(w+' '+s+'px Oxanium')}) }
for(const s of S) for(const k in I){ const [px,py]=place(s,s); g.save(); g.translate(px,py); g.scale(s/24,s/24); g.lineWidth=2.1; g.stroke(new Path2D(I[k])); g.restore(); out.icons.push([px,py,s,s]) }
out.bottom=y+row; out.png=c.toDataURL('image/png'); const e=document.createElement('pre'); e.id='o'; e.textContent=JSON.stringify(out); document.body.append(e) })'''
html = ('<!doctype html><meta charset="utf-8"><link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Oxanium:wght@600;700;800&display=block">'
        '<body style="font-family:Oxanium"><b>.</b><script>' + JS % (json.dumps(FONTS), json.dumps(ICONS), json.dumps(SIZES), W, H) + '</script>')
with tempfile.TemporaryDirectory() as t:
    f = Path(t) / 'a.html'; f.write_text(html, encoding='utf-8')
    dom = subprocess.run([CHROME, '--headless=new', '--disable-gpu', f'--user-data-dir={t}/p', '--virtual-time-budget=8000', '--dump-dom', f.as_uri()], capture_output=True, timeout=90).stdout.decode('utf-8')
    o = json.loads(re.search(r'<pre id="o">(.*?)</pre>', dom, re.S).group(1).replace('&amp;', '&'))
    p = Path(t) / 'a.png'; p.write_bytes(base64.b64decode(o['png'].split(',')[1])); px = png.read(p)
assert all(f['ok'] for f in o['fonts']); h = (o['bottom'] + 4) & ~3; assert h <= H, h
out = struct.pack('<4sHHHH', b'EUI1', W, h, len(FONTS), len(o['icons']))
for f in o['fonts']:
    G = {g[0]: g[1:] for g in f['glyphs']}; out += struct.pack('<HhhH', f['size'], f['asc'], f['desc'], 0)
    for i in range(256): out += struct.pack('<HHBBbbHH', *(G.get(i) or G[63]), 0)
for i in o['icons']: out += struct.pack('<HHHH', *i)
out += px[:h, :, 3].astype(np.uint8).tobytes()
(HERE.parent / 'assets/ui.bin').write_bytes(out); print('ui.bin', len(out), 'height', h)
