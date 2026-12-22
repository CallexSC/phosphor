"""Rebuild the offline proof book with Python 3.14. No device or network access."""
from pathlib import Path
from html import escape
out=Path(__file__).resolve().parent

themes=['VFD Cyan','Amber CRT','Green Phosphor','IBM Blue','Monochrome','High Contrast']
palettes=['061417 b7d9d8 68fff1 509e9e ffc778','190f06 ffe1b4 ffb343 c58846 fff0cd','05150b caf3cc 72ff8d 56ab70 eaff99','051367 f0f3ff 76ffff 91adff ffff78','121212 dddddd ffffff a0a0a0 ffffff','000000 ffffff ffff00 ffffff 00ffff']
html=['''<!doctype html><html lang=en><meta charset=utf-8><title>PST • FT-01B proof book</title>
<meta name=viewport content="width=device-width, initial-scale=1">
<style>
body{background:#101618;color:#c3d6d5;font:16px/1.5 system-ui;max-width:1200px;margin:2em auto;padding:0 12px}
a,button{color:#74f6e8}button{background:#102527;border:1px solid;padding:.6em;cursor:pointer}
nav{display:flex;flex-wrap:wrap;gap:6px 20px}h1{font-size:1.55em}h2{font-size:1em;margin-top:3em}
pre{margin:0;font:16px/1.2 'Courier New',monospace;font-variant-ligatures:none}
article{container-type:inline-size;position:relative;margin:1em 0;aspect-ratio:100/60}
pre{font-size:1.38cqw;line-height:1.666666cqw;position:absolute;inset:0;overflow:hidden}
pre span{font-family:Consolas,'Segoe UI Symbol',monospace;display:inline-block;width:0.833333cqw;text-align:center;vertical-align:top}b,i,u{font-weight:normal;font-style:normal;text-decoration:none}b{color:var(--b)}i{color:var(--i)}u{color:var(--u)}
mark{color:var(--bg);background:var(--b)}
@media print{article{break-inside:avoid;print-color-adjust:exact}h2{break-after:avoid}}
</style><h1>PHOSPHOR   /   SERVICE TERMINAL</h1>
<p>FT-01B &nbsp; · &nbsp; 120 × 36 cell proofs &nbsp; · &nbsp; All devices, events and readings simulated. <a href="case-a.svg">Proposal A reference</a>. Controls inside the frames are illustrations.</p>''']
nav=[]
def start(section,theme=0):
 global cells,pal
 pal=palettes[theme].split()
 cells=[[(' ',0)]*120 for _ in range(36)]
 put(3,1,'P S T   /   '+section.upper(),1)
 put(72,1,'SIMULATION    0.1.0-dev.2',3)
 put(2,2,'═'*96,2)
 put(2,27,'─'*96,2)
 put(3,28,'F1  Help      Tab  Next      Enter  Select      Esc  Back',1)
 put(79,28,themes[theme].rjust(18),3)
def put(x,y,s,c=0):
 assert x>=0 and x+len(s)<=100 and 0<=y<30,(x,y,s)
 if y in (1,2,27,28):
  if y>=27:y+=6
  if x>=72:x+=20
  if x==2:s=s[0]*116
 else:x,y=x+10,y+3
 cells[y][x:x+len(s)]=[(a,c) for a in s]
def box(x,y,w,h,title):
 for j in range(h):
  s=('╭'+'─'*(w-2)+'╮' if not j else '╰'+'─'*(w-2)+'╯' if j==h-1 else '│'+' '*(w-2)+'│')
  put(x,y+j,s,2)
 put(x+3,y,' '+title+' ',1)
def render():
 bg,fg,b,i,u=pal
 p=f'<pre style="background:#{bg};color:#{fg};--bg:#{bg};--b:#{b};--i:#{i};--u:#{u}">'
 from itertools import groupby
 for line in cells:
  for c,g in groupby(line,key=lambda z:z[1]):
   tag=['','b','i','u','mark'][c]
   s=''.join(f'<span>{escape(z[0])}</span>' if ord(z[0])>127 else escape(z[0]) for z in g)
   p+=f'<{tag}>{s}</{tag}>' if tag else s
  p=(p[:-1]+'&#32;' if p.endswith(' ') else p)+'\n'
 return p+'</pre>'
def page(name,content=None):
 n=len(nav)+1
 nav.append(f'<a href="#p{n}">{name}</a>')
 html.append(f'<h2 id=p{n}>{n:02} &nbsp; {name} &nbsp; <a href="#">↑</a></h2><article>'+(content or render())+'</article>')
def intro(t):
 start('drawing  /  349-A')
 def mark(x,y,s,c=1):
  assert 0<=x<=120-len(s) and 0<=y<36,(x,y,s)
  cells[y][x:x+len(s)]=[(a,c) for a in s]
 for y in range(4,32,2):
  for x in range(4,117,4):
   if x<=(t+1)*20:mark(x,y,'·',2)
 def trace(x,y,s,at,c=1):
  mark(x,y,s[:max(0,(t-at+1)*9)],c)
 def outline(x,y,w,h,at,c):
  trace(x,y,'╭'+'─'*(w-2)+'╮',at,c)
  trace(x,y+h-1,'╰'+'─'*(w-2)+'╯',at+1,c)
  for j in range(1,h-1):
   if j<=(t-at+1)*3:mark(x,y+j,'│'+' '*(w-2)+'│',c)
 if 4<=t<22:
  for x in (16,95):
   for j in range(4,31):mark(x,j,'┊',2)
  for j in (11,25):trace(5,j,'┄'*108,4,2)
 if t>=7:
  trace(20,9,'╭'+'─'*78+'╮',7,2)
  trace(18,10,'╱'+'─'*77+'╲   │',8,2)
  for j in range(11,min(24,t+5)):mark(96,j,'   │',2)
  if t>=16:
   mark(96,24,'───╯',2)
   mark(96,25,'╱',2)
   mark(76,9,'▀▀▀  ▀▀▀  ▀▀▀',3)
   mark(60,9,'╷╷╷╷╷╷',2)
   outline(96,15,4,5,16,1)
   for j in range(16,19):mark(97,j,'▐',2)
  outline(16,11,80,15,8,1)
 if t>=13: outline(18,12,76,13,13,2)
 if t>=16: outline(21,13,70,11,16,1)
 if t>=20:
  trace(16,6,'├'+'─'*34+' 98.50 mm '+'─'*34+'┤',20,2)
  mark(51,6,' 98.50 mm ',3)
  for j in range(11,26):mark(11,j,'┬' if j==11 else '┴' if j==25 else '│',2)
  mark(3,18,'34.80 mm',3)
  mark(100,17,'─── USB-C',3)
  trace(21,27,'├'+'─'*68+'┤',20,2)
  mark(43,28,'84.00 × 22.58    640 × 172',3)
  mark(4,30,'A  /  18650',2)
  mark(92,30,'31.80 mm  DEPTH',2)
 if t>=25:
  font={'8':[31,17,31,17,31],'R':[30,17,30,18,17],'E':[31,16,30,16,31],'A':[14,17,31,17,17],'D':[30,17,17,17,30],'Y':[17,10,4,4,4]}
  for k,a in enumerate('88888' if t<30 else 'READY'):
   for j,row in enumerate(font[a]):
    for bit in range(5):
     if row&(16>>bit) and k<=t-25:mark(27+12*k+bit*2,16+j,'██')
 if t>=30:trace(33,30,'P H O S P H O R    S E R V I C E    T E R M I N A L',30)
 mark(3,34,'Any key or click  Skip introduction                       ')
 return render()

frames=[intro(t) for t in range(40)]
page('Construction',frames[19])
page('Ready',frames[-1])
page('Four-second study',frames[-1])
# Encode only the runs that change between successive frames.
import json

def patches(a,b):
 a,b=a.splitlines(),b.splitlines()
 return [[i,y] for i,(x,y) in enumerate(zip(a,b)) if x!=y]
changes=[patches(frames[i-1],frame) for i,frame in enumerate(frames)]
html.append('''<button id="replay">▶ Replay four seconds</button>
<script>
const proof=document.querySelector('article:nth-of-type(3)'), ready='''+json.dumps(frames[-1],ensure_ascii=False)+''';
const changes='''+json.dumps(changes,ensure_ascii=False)+''';
let timer;
function stop(){clearInterval(timer);proof.innerHTML=ready}
document.querySelector('#replay').onclick=function(){
 stop();
 if(matchMedia('(prefers-reduced-motion: reduce)').matches){this.textContent='Reduced motion';return}
 let rows=ready.split('\\n'),i=0;
 function step(){
  for(const [j,row] of changes[i])rows[j]=row;
  proof.innerHTML=rows.join('\\n');
  if(++i===changes.length)clearInterval(timer)
 }
 step();timer=setInterval(step,100)
};
addEventListener('keydown',stop);addEventListener('pointerdown',stop);
</script>''')
def mascot(x,y,face):
 put(x,y,'╭─────────────┬┬┬───╮',1)
 put(x,y+1,'│'+face.center(19)+'╢',1)
 put(x,y+2,'╰───────────────────╯',1)
def menu(t):
 start('main console',t);box(4,5,50,20,'SERVICE INDEX');box(57,5,39,20,'LINK MONITOR')
 for j,s in enumerate(['Backup Device','Full Firmware Flash','Partial Firmware Flash','Restore Backup','Settings','Help / User Guide','Licenses & Credits','Exit Terminal']):
  put(8,7+j*2,(' > ' if j==0 else '   ')+str(j+1)+'   '+s.ljust(32),4 if j==0 else 0)
 mascot(66,9,'•   ∪   •');put(67,14,'STANDBY   /   IDLE',3)
 put(61,17,'No device selected.');put(61,19,'Connect a USB data cable');put(61,20,'to begin identification.')
 put(6,3,'PHOSPHOR SERVICE TERMINAL',1)
 page('Main menu · '+themes[t])
menu(0)
def screen(title,head,lines,action):
 start(title);box(6,5,88,20,head)
 for j,s in enumerate(lines):put(11,7+j,s.lstrip('!'),3 if s.startswith('!') else 0)
 put(11,22,' '+action+' ',4);page(title)
screen('Guided discovery','LINK TEST    03 / 04',[
'Connect only the unit you want to service. Keep other USB hardware in place.','',
'01   CONNECT       COM3   COM5           [OK]','02   DISCONNECT    COM3                  [COM5 disappeared]',
'03   RECONNECT     COM3   COM8           [candidate returned]','','!COM8 is a candidate. Identity still needs verification.','',
'USB location matches     Serial unavailable     Chip ID pending','','> serial.tools.list_ports.comports()      2 entries','No port opened. Close serial monitors before continuing.'],'Verify candidate    ↵')
screen('Partial flash','PLAN REVIEW    /    NO WRITE',[
'Unit       DEMO-02     Rev1.1     ESP32-S3     16 MiB     Development',
'Bundle     LAB-DEMO    Signed     Layout matched     ota_0 selected','',
'WRITE      0x010000    app0       firmware.ino.bin',
'SKIP       0x910000    assets     Exact pack bytes already present','',
'KEEP       Bootloader, table, selector, app1, NVS, LittleFS, secure_nvs','',
'!The running application will be replaced in place.',
'!Losing power can prevent boot. Recovery is never guaranteed.','',
'Required   Two matching full reads before final confirmation.'],'Create safety backup')
screen('Security transition','BLOCKED    /    FIRST BOOT',[
'!Development   →   Secure Boot V2 + flash encryption',
'Package declares permanent key enrollment and restricted download mode.','',
'Older unsigned images may stop booting. Existing plaintext backups may',
'be unusable. Encrypted data can depend on this chip and flash address.',
'Future USB readback and recovery may be unavailable.','',
'!This terminal cannot authorize provisioning.',
'No writes made. Acknowledgment only closes this notice.','',
'Select a compatible package or contact the device maintainer.'],'Acknowledge and return')
start('backup device');box(5,4,90,8,'READ 2 OF 2    /    INDEPENDENT COPY');mascot(9,6,'•   →   •')
put(34,7,'▪  ▪  ▪  >  HOST',3);put(55,7,'8,388,608 / 16,777,216 bytes')
put(34,9,'█'*26+'░'*26+'  50%',1);box(5,13,90,13,'OUTPUT   /   04–10 OF 10   ↑ ↓   PgUp PgDn')
for j,s in enumerate(['14:28:01  PST worker   esptool 5.7.0    read 1 exit 0','14:28:02  stdout       16777216 bytes    SHA-256 recorded','14:28:03  argv         esptool --chip esp32s3 --port COM8 --baud 921600','                       --after no-reset read-flash 0 0x1000000 <private-file>','14:28:04  stdout       Reading flash ...','14:28:08  stderr       (empty)','14:28:09  status       Comparing hashes after EOF    /    exit pending']):put(9,15+j,s)
put(9,23,'[ Copy ]     [ Save log ]     [ Cancel read ]',1);page('Active backup')
screen('Settings','LOCAL PREFERENCES',[
'Firmware      <LocalAppData>\\Phosphor\\PST\\Firmware        [ Browse ]',
'Backups       <LocalAppData>\\Phosphor\\PST\\Backups         [ Browse ]',
'Logs          <LocalAppData>\\Phosphor\\PST\\Logs            [ Browse ]','',
'Theme         ◀  VFD Cyan  ▶','','[x]  Startup animation          [x]  Operation animation',
'[ ]  Save logs automatically    [x]  Show first-run guide','',
'!Backups can contain passwords and private appointments.',
'Use a private local folder. Check free space before reading.'],'Save settings')
screen('First-run guide','QUICK START   /   01',[
'Service one Wavy at a time. Use stable power and a USB data cable.',
'Disconnect and reconnect when prompted. Verify the unit before reading.',
'Choose a trusted package for your board. Keep a private verified backup.','',
'Partial keeps settings. Full offers Keep or Clean. Clean removes local data.',
'Restore replaces current data and requires a compatible same-unit copy.',
'Security settings can prevent reads, boot or recovery. Stop if blocked.','',
'Copy output or save a redacted log. Set folders and motion in Settings.',
'Press F1 to reopen this guide.','','[ ]  Do not show this guide on startup again.'],'I understand')
screen('Launch notice','EVERY LAUNCH',[
'!Firmware flashing is at your own risk.',
'Incorrect flashing can make your device unusable.',
'A verified backup cannot guarantee recovery.','',
'This software is provided without warranty to the extent permitted by law.',
'Your statutory rights remain unaffected.','','[ ]  I have read and understand the risks.','','Continue is locked until acknowledged.'],'Exit')
screen('Full firmware flash','CHOOSE WHAT TO KEEP',[
'>  1   Keep my settings     [recommended]','       Reinstall the boot files, application and pictures.',
'       Check Wi-Fi, device settings and appointments after restart.','','   2   Clean installation',
'       Start again with the Christmas defaults. Removes local data.',
'       Available only on eligible development units.','',
'Both choices need a verified backup. Your memory card stays untouched.','',
'For an application update only, go back and choose Partial Firmware Flash.'],'Review keep-settings plan')
screen('Backup verified','TWO READS MATCH',[
'Device     DEMO-02          16 MiB          USB link unchanged',
'Read 1     16,777,216 bytes                 [OK]',
'Read 2     16,777,216 bytes                 [OK]',
'SHA-256    Equal and rechecked from disk   [OK]',
'Receipt    Saved and authenticated         [OK]','',
'Folder     Backups / DEMO-02 / EXAMPLE-A','',
'!Keep this copy private. It may contain passwords and appointments.',
'!A verified copy cannot guarantee recovery. No firmware has been written.'],'Review changes')
screen('Confirm clean installation','REMOVE LOCAL DATA    /    DEMO-02',[
'!Wi-Fi profiles, settings, alarms and Agenda entries will be removed.',
'!The previous application and fallback slot will also be lost.','',
'Install    Christmas firmware and matching pictures',
'Keep       Memory card and permanent hardware configuration',
'Backup     EXAMPLE-A    Two matching reads    Verified','',
'[ ]  I understand that this removes my local data.',
'     Enter the displayed unit suffix  02    [      ]','',
'     [ View all ranges ]       [ Erase and install · locked ]'],'Cancel')
screen('Interrupted installation','STOP    /    DEVICE MAY BE INCOMPLETE',[
'!USB connection lost while replacing the application.',
'!Keep power connected. Do not start the Wavy or repeat the installation.','',
'Original backup   EXAMPLE-A    Preserved',
'Last confirmed    Safety backup and write plan saved',
'Current contents  Unknown','',
'Reconnect this Wavy using its data cable. Close other serial tools.',
'We will identify it again before reading anything.','',
'[ Save log ]      [ Recovery help ]'],'Check connection')
screen('Recovery review','RETURN TO THE LAST VERIFIED COPY',[
'Unit and security checks         [OK]  DEMO-02',
'Original backup                  [OK]  EXAMPLE-A   Trusted before update',
'Current interrupted state        [OK]  EXAMPLE-B   Two new reads',
'Changes outside approved range   None','',
'!The installed application is incomplete. It will not be started.',
'Restore the original verified state, including the settings from that time.',
'The interrupted copy stays available for diagnosis only.','',
'[ Review affected sectors ]     [ Continue to restore confirmation ]'],'Cancel')
screen('Recovery blocked','NO WRITE    /    KEEP BOTH FILES',[
'!The second read was interrupted. The current backup is incomplete.',
'Your original backup EXAMPLE-A is still safe.','',
'Keep stable power and check the data cable. Retry identification and reads.',
'If this continues, save a redacted log and ask the maintainer for help.',
'Do not send your backup with the log.','',
'[ Retry checks ]       [ Save log ]'],'Recovery help')
for t in range(1,6):menu(t)
start('Wavy  /  state sheet')
for j,(name,face,msg) in enumerate([('Standby','•   ∪   •','Select a task'),('Waiting','–   .   –','Waiting for USB ...'),('Backup','•   →   •','▪  ▪  ▪  →  HOST'),('Flashing','•   ←   •','←  ▪  ▪  ▪  HOST'),('Verification','>   _   <','Checking readback ...'),('Success','^   ▿   ^','[OK] Readback verified'),('Error','o   ∩   o','[!] Link lost. Keep backup. Open recovery.')]):
 y=4+3*j;mascot(6,y,face);put(31,y+1,name.upper(),1);put(49,y+1,msg,3)
page('Wavy state sheet')
html.insert(1,'<nav>'+' '.join(nav)+'</nav>')
(out/'previews.html').write_text('\n'.join(html)+'</html>\n',encoding='utf8',newline='\n')
