from pathlib import Path
import hashlib, html, io, json, re, shutil, zipfile, csv
from markdown_it import MarkdownIt
from PIL import Image

base=Path(__file__).resolve().parent.parent
wavy=base/'Wavy'; man=wavy/'Manual'; assets=man/'assets'; shots=assets/'screenshots'; shots.mkdir(parents=True,exist_ok=True)
guide=(wavy/'Update'/'FLASHING_GUIDE.md').read_text(encoding='utf-8')
source=(base/'work'/'manual.md').read_text(encoding='utf-8')
z=zipfile.ZipFile(base/'Phosphor_Christmas_RC1_ScreenshotsX.zip')
pngs={}
for n in z.namelist():
    if n.lower().endswith('.png'):
        leaf=Path(n).name
        if leaf in pngs: raise RuntimeError('Duplicate screenshot name: '+leaf)
        pngs[leaf]=n
index=next(n for n in z.namelist() if n.endswith('SCREENSHOT_INDEX.csv'))
rows={Path(r['RelativeFile']).name:r for r in csv.DictReader(io.StringIO(z.read(index).decode('utf-8-sig')))}
manifest_name=next(n for n in z.namelist() if n.endswith('SHA256SUMS.txt'))
manifest={}
for line in z.read(manifest_name).decode('utf-8-sig').splitlines():
    m=re.match(r'^([0-9a-fA-F]{64})\s+\*?(.+)$',line.strip())
    if m: manifest[Path(m.group(2).replace('\\','/')).name]=m.group(1).lower()
print('Screenshot inputs:',len(pngs),'manifest entries:',len(manifest))
used={}; missing=[]
def E(x):return html.escape(str(x),quote=True)
def copy_shot(name):
    if name not in pngs or name not in rows:
        missing.append(name); return None
    b=z.read(pngs[name]); digest=hashlib.sha256(b).hexdigest()
    if name in manifest and digest!=manifest[name]: raise RuntimeError('Screenshot digest mismatch: '+name)
    im=Image.open(io.BytesIO(b)); assert im.size==(640,172),name
    assert not any(t in name.lower() for t in ('crash','cereal','startup_movie','movie_')) or pngs[name].split('/')[1]=='06_UTILITIES_GAMES',name
    (shots/name).write_bytes(b); used[name]={'sha256':digest,'manifest_match':manifest.get(name)==digest,'id':rows[name]['ID']}
    return 'assets/screenshots/'+name

def figure(names,cap,illustration=False):
    if illustration:
        n=names[0][1]; assert (assets/'illustrations'/n).is_file(); path='assets/illustrations/'+n
        return f'<figure class="illustration"><div class="screenlabel"><span>TECHNICAL ILLUSTRATION</span><span>SCHEMATIC · NTS</span></div><a class="diagram-link" href="{E(path)}" target="_blank" rel="noopener"><img loading="lazy" src="{E(path)}" alt="{E(cap)}"></a><figcaption>{E(cap)}</figcaption></figure>'
    available=[]
    for theme,name in names:
        p=copy_shot(name)
        if p:available.append((theme,name,p))
    if not available:return ''
    theme,name,p=available[0]
    alt=cap+(f' ({theme} theme)' if theme else '')
    tabs=''
    if len(available)>1:
        tabs='<div class="theme-tabs" aria-label="Screenshot theme">'+''.join(f'<a href="{E(a)}" class="theme-tab" aria-current="{str(i==0).lower()}" data-alt="{E(cap+" ("+t+" theme)")}" target="_blank" rel="noopener">{E(t)}</a>' for i,(t,n,a) in enumerate(available))+'</div>'
    return f'<figure class="screen"><div class="screenlabel"><span>ON-SCREEN REFERENCE</span><span>640 × 172 · RC1</span></div>{tabs}<a class="screen-link" href="{E(p)}" target="_blank" rel="noopener"><img loading="lazy" src="{E(p)}" alt="{E(alt)}" class="screen-img" width="640" height="172"></a><figcaption><strong>DISPLAY</strong>{E(cap)}</figcaption></figure>'

md=MarkdownIt('commonmark',{'html':True}).enable('table')
def slug(s):return re.sub(r'[^a-z0-9]+','-',s.lower()).strip('-') or 'section'
def wrap_commands(s):
    def command(m):
        language=m.group(1) or ''; pre=m.group(2)
        return f'<div class="command"><div class="commandbar"><span>{E(language.upper() or "TEXT")}</span><button class="copy" type="button" aria-label="Copy command" hidden>Copy</button></div><pre><code class="language-{E(language)}">{pre}</code></pre></div>'
    return re.sub(r'<pre><code(?: class="language-([^"]+)")?>(.*?)</code></pre>',command,s,flags=re.S)
def headings(s,prefix):
    seen={}
    def sub(m):
        label=html.unescape(re.sub(r'<[^>]+>','',m.group(2)))
        id=prefix+'-'+slug(label); seen[id]=seen.get(id,0)+1
        if seen[id]>1:id+='-'+str(seen[id])
        return f'<h{m.group(1)} id="{E(id)}">{m.group(2)}</h{m.group(1)}>'
    return re.sub(r'<h([1-4])>(.*?)</h\1>',sub,s,flags=re.S)
def render_guide(prefix):
    # Demote only the leading title in the embedded chapter; commands are unchanged.
    g=md.render(guide)
    return headings(wrap_commands(g),prefix)

def render_body(s,prefix):
    parts=[]; chunk=[]
    def flush():
        if chunk:
            parts.append(headings(wrap_commands(md.render('\n'.join(chunk))),prefix));chunk.clear()
    for line in s.splitlines():
        if line.startswith('@guide'):
            flush();parts.append('<div class="guideblock">'+render_guide(prefix+'-guide')+'</div>');continue
        if line.startswith(('@shot ','@themes ','@illustration ')):
            flush();kind,val=line.split(' ',1);raw,cap=val.split(' || ',1)
            if kind=='@themes': names=[tuple(x.split(':',1)) for x in raw.split('|')]
            else:names=[('',raw)]
            parts.append(figure(names,cap,kind=='@illustration'));continue
        chunk.append(line)
    flush();return ''.join(parts)

def mast(home,version=True):
    return f'<a class="skip" href="#content">Skip to content</a><header class="mast"><a class="brand" href="{E(home)}">PHOSPHOR<small>CHRISTMAS MAGIC / 2026</small></a><div class="mastlinks"><span class="version mono">v2.0.3-126-g7134d85</span><a href="#content">Contents</a><a href="#top">Top</a></div></header>'
dialog='<dialog class="lightbox" id="lightbox" aria-label="Enlarged illustration"><button type="button">Close ×</button><img alt=""><p></p></dialog>'
def shell(title,body,style='assets/styles/manual.css',script='assets/scripts/manual.js'):
    return '<!doctype html>\n<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><meta name="description" content="Phosphor Christmas Magic 2026 offline owner’s handbook"><title>'+E(title)+'</title><link rel="stylesheet" href="'+E(style)+'"></head><body id="top">'+body+'<footer class="footer">PHOSPHOR · Christmas Magic 2026 · Owner’s edition · Offline documentation · '+E('v2.0.3-126-g7134d85')+'</footer>'+dialog+'<script src="'+E(script)+'" defer></script></body></html>'

chunks=re.split(r'^# (.+)\n',source,flags=re.M)[1:]
chapters=[(chunks[i],chunks[i+1]) for i in range(0,len(chunks),2)]
ids=[slug(t) for t,_ in chapters]; assert len(set(ids))==len(ids)
toc=''.join(f'<li><a href="#{E(i)}"><span class="num">{n+1:02d}</span><span>{E(t)}</span></a></li>' for n,(i,(t,_)) in enumerate(zip(ids,chapters)))
sidebar='<aside class="sidebar" aria-label="Chapter navigation"><h2>Find a chapter</h2><label class="searchlabel" for="search">Search the handbook</label><input id="search" type="search" placeholder="Try battery, radio…" disabled><div id="results" class="searchresults" aria-live="polite" hidden></div><noscript><p>Search needs JavaScript; use your browser’s Find (Ctrl+F).</p></noscript><h2>Contents</h2><nav aria-label="Chapters"><ol class="toc">'+toc+'</ol></nav><span class="version mono">RC1 · OWNER’S EDITION<br>Offline · English</span></aside>'
body=[]
for n,(title,raw) in enumerate(chapters):
    i=ids[n]
    prev='' if n==0 else f'<a href="#{ids[n-1]}"><small>Previous</small>{E(chapters[n-1][0])}</a>'
    nxt='' if n+1==len(ids) else f'<a href="#{ids[n+1]}"><small>Next</small>{E(chapters[n+1][0])}</a>'
    body.append(f'<section class="chapter" id="{i}" aria-labelledby="{i}-title"><header class="chapterhead"><div class="eyebrow">Chapter {n+1:02d} / {len(chapters):02d}</div><h1 id="{i}-title">{E(title)}</h1><div class="rule"></div></header>{render_body(raw,i)}<nav aria-label="Chapter {n+1} navigation">{prev}{nxt}</nav></section>')
if missing:print('Missing screenshot references (correct before final):',sorted(set(missing)))
manual_html=shell('Phosphor — Christmas Magic Owner’s Handbook',mast('#top')+'<div class="layout">'+sidebar+'<main class="main" id="content">'+''.join(body)+'</main></div>')
(man/'index.html').write_text(manual_html,encoding='utf-8')
(wavy/'Update'/'index.html').write_text(shell('Phosphor — Firmware update & recovery',mast('../START.html')+'<main class="entry" id="content"><section class="chapter"><header class="chapterhead"><div class="eyebrow">Technical service instructions</div><h1>Firmware update &amp; recovery</h1><div class="rule"></div></header><p><a href="FLASHING_GUIDE.md">Plain Markdown guide</a> · <a href="../Manual/index.html">Owner’s handbook</a> · <a href="../START.html">Start</a></p><div class="guideblock">'+render_guide('update')+'</div></section></main>','../Manual/assets/styles/manual.css','../Manual/assets/scripts/manual.js'),encoding='utf-8')
start=shell('Phosphor — Christmas Magic 2026',mast('#top')+'<main class="entry" id="content"><div class="entryhero"><div class="sub">Owner’s edition · Made for Robin</div><h1>Christmas<br>Magic<span style="color:var(--accent)">.</span></h1><p>Your Phosphor desk companion, ready for Christmas. Explore the owner\'s handbook first, or use the verified firmware guide if you want to update Wavy.</p><div class="version mono">Christmas-2026-RC1 / v2.0.3-126-g7134d85</div></div><figure class="screen"><div class="screenlabel"><span>PHOSPHOR / 640 × 172</span><span>RC1</span></div><a class="screen-link" href="Manual/assets/screenshots/vfd_clock.png"><img src="Manual/assets/screenshots/vfd_clock.png" class="screen-img" alt="Phosphor VFD clock display" width="640" height="172"></a><figcaption>Time, music, little worlds and more, in four visual styles.</figcaption></figure><nav class="entrynav" aria-label="Start here"><a href="Manual/index.html"><strong>01 / Owner’s handbook</strong><span>Begin here. Learn the controls, settings, battery safety and every page.</span></a><a href="Update/index.html"><strong>02 / Firmware update</strong><span>Windows instructions, a verified backup and safe recovery.</span></a><a href="Update/FLASHING_GUIDE.md"><strong>03 / Markdown guide</strong><span>The same technical instructions as plain text.</span></a></nav><blockquote><p><strong>Personal Christmas build:</strong> use disposable guest-network credentials and non-sensitive appointments. All full backup images are private. Read the update instructions before connecting to flash.</p></blockquote></main>','Manual/assets/styles/manual.css','Manual/assets/scripts/manual.js')
start=re.sub(r'(<figure class="screen">.*?</figure>)(<nav class="entrynav".*?</nav>)',r'\2\1',start,flags=re.S)
(wavy/'START.html').write_text(start,encoding='utf-8')
(base/'work'/'selected_screenshots.json').write_text(json.dumps(used,indent=2),encoding='utf-8')
print('Chapters:',len(chapters),'selected authentic screenshots:',len(used),'manifest verified:',sum(x['manifest_match'] for x in used.values()),'missing:',len(set(missing)))
if missing:raise SystemExit(2)
