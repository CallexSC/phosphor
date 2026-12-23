from pathlib import Path
from PIL import Image, ImageDraw
import zipfile, importlib.util, csv, io

p=Path(__file__).parent
files=sorted((p/'photos').iterdir())
a=Image.new('RGB',(960,760),'#edf1ee'); d=ImageDraw.Draw(a)
for i,f in enumerate(files):
    im=Image.open(f).convert('RGB'); print(i,f.name,im.size)
    im.thumbnail((300,220)); x=(i%3)*320;y=(i//3)*250
    a.paste(im,(x+(300-im.width)//2,y)); d.text((x+4,y+222),str(i)+'  '+f.name[:32],fill='black')
a.save(p/'photo-contact.png')
print('markdown',bool(importlib.util.find_spec('markdown')),'markdown_it',bool(importlib.util.find_spec('markdown_it')),'playwright',bool(importlib.util.find_spec('playwright')))
z=zipfile.ZipFile(p.parent/'Phosphor_Christmas_RC1_ScreenshotsX.zip')
assert z.testzip() is None
idx=next(n for n in z.namelist() if n.endswith('SCREENSHOT_INDEX.csv'))
rows=list(csv.DictReader(io.StringIO(z.read(idx).decode('utf-8-sig'))))
print('Screenshot index fields:',list(rows[0])); print('Example',rows[0]); print('PNG entries:',sum(n.endswith('.png') for n in z.namelist()))
