from pathlib import Path
import json, re, subprocess, html

BASE=Path(__file__).resolve().parent.parent
WORK=BASE/"work"
meta=json.loads((WORK/"verification.json").read_text())
root=Path(meta["verified_extract"])/"full"/"Wavy"
edge=r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe"
profile=WORK/"edge-qa-profile"
common=[edge,"--headless=new","--disable-gpu","--disable-extensions","--no-first-run","--no-default-browser-check","--disable-background-networking","--user-data-dir="+str(profile)]
def run(args, url, t=55):
    p=subprocess.run(common+args+[url],capture_output=True,timeout=t)
    if p.returncode: print("Edge exit",p.returncode,repr(p.stderr[-500:]))
    return p
manual=root/"Manual/index.html"
qa=manual.with_name("qa-test.html")
script=r"""<script>
window.addEventListener('load',async()=>{
let results={};
try{
 const first=document.querySelector('figure.screen:has(.theme-tab)');
 const tabs=first.querySelectorAll('.theme-tab'),img=first.querySelector('img');
 const before=img.getAttribute('src'); tabs[1].click();
 results.theme=img.getAttribute('src')===tabs[1].getAttribute('href')&&img.getAttribute('src')!==before&&tabs[1].getAttribute('aria-current')==='true';
 const search=document.querySelector('#search'); search.value='battery';search.dispatchEvent(new Event('input'));
 results.search=!search.disabled&&!document.querySelector('#results').hidden&&document.querySelector('#results a')!==null;
 search.dispatchEvent(new KeyboardEvent('keydown',{key:'Escape'}));results.searchEscape=document.querySelector('#results').hidden;
 first.querySelector('.screen-link').click();const dialog=document.querySelector('#lightbox');
 results.lightbox=dialog.open&&dialog.querySelector('img').src===first.querySelector('.screen-link').href;
 dialog.querySelector('button').click();results.close=!dialog.open;
 const copy=document.querySelector('.copy');copy.click();
 await new Promise(r=>setTimeout(r,350));
 results.copy=copy.textContent==='Copied'||copy.textContent==='Selected - press Ctrl+C';
 results.width=document.documentElement.scrollWidth;
 results.viewport=window.innerWidth;
 results.image=img.complete&&img.naturalWidth===640;
}catch(e){results.error=String(e);}
document.body.setAttribute('data-qa',JSON.stringify(results));
});
</script>"""
qa.write_text(manual.read_text(encoding="utf-8").replace("</body>",script+"</body>"),encoding="utf-8")
results={}
for name,size in [("desktop","1440,1000"),("mobile","390,844")]:
    p=run(["--window-size="+size,"--virtual-time-budget=5000","--dump-dom"],qa.as_uri())
    d=p.stdout.decode("utf-8",errors="replace")
    match=re.search(r'data-qa="([^"]+)"',d)
    results[name]=json.loads(html.unescape(match.group(1))) if match else {"error":"QA result missing"}
    print(name,results[name])
    out=WORK/("manual-"+name+".png")
    run(["--window-size="+size,"--screenshot="+str(out)],manual.as_uri())
    results[name]["render"]=out.is_file()
start=WORK/"start-render.png"
run(["--window-size=1440,1000","--screenshot="+str(start)],(root/"START.html").as_uri())
results["start_render"]=start.is_file()
update=WORK/"update-render.png"
run(["--window-size=1440,1000","--screenshot="+str(update)],(root/"Update/index.html").as_uri())
results["update_render"]=update.is_file()
pdf=WORK/"manual-print-qa.pdf"
run(["--print-to-pdf="+str(pdf),"--no-pdf-header-footer"],manual.as_uri(),t=90)
results["print_pdf"]=pdf.is_file() and pdf.stat().st_size>10000
results["print_size"]=pdf.stat().st_size if pdf.exists() else 0
qa.unlink()
(WORK/"browser_verification.json").write_text(json.dumps(results,indent=2),encoding="utf-8")
print(json.dumps(results,indent=2))
