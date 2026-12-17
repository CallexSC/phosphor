#pragma once
namespace agenda {
constexpr char page[] = R"HTML(<!doctype html>
<meta charset=utf-8><meta name=viewport content="width=device-width, initial-scale=1">
<title>Phosphor Agenda</title>
<style>
body{max-width:38rem;margin:5vh auto;padding:1rem;background:#111b20;color:#dcebf0;font:17px system-ui}
h1,small{color:#69edce;letter-spacing:.07em}input,button{padding:.65rem;margin:.25rem 0;font:inherit;border:0;border-radius:.35rem}
button{background:#75ead2;cursor:pointer}li{padding:.8rem 0;border-bottom:1px solid #456;overflow-wrap:anywhere}
ul{list-style:none;padding:0}output{color:#ffd27c;display:block;margin:1rem 0}#title{width:90%}
</style>
<small>PHOSPHOR / LOCAL</small><h1>Agenda</h1>
<p>Device local time. Changing zone keeps the displayed date and time. Avoid skipped or repeated hours. Use only on a trusted network. HTTP is unencrypted.</p>
<form id=login autocomplete=off><label>Device code <input id=pin type=password maxlength=16 required></label> <button>Unlock</button></form>
<output id=status role=status></output>
<section hidden id=editor><form id=entry autocomplete=off>
<label>Title<br><input id=title required maxlength=38 placeholder="Up to 38 printable ASCII characters"></label><p>
<label>Date <input type=date min=2026-01-01 max=2099-12-31 id=date required></label>
<label>Time <input type=time id=time required></label></p>
<button id=save>Add</button> <button type=button id=cancel>Cancel</button></form>
<ul id=list></ul><button id=lock>End session</button></section>
<script>
'use strict';
const $=id=>document.getElementById(id);
let key='',index=-1,busy=false,closing=false,timer,epoch=0;
function reset(){index=-1;$('entry').reset();$('save').textContent='Add'}
function conceal(){
 clearTimeout(timer);reset();$('pin').value='';$('list').replaceChildren();$('editor').hidden=true
}
function clearPage(confirmed=false){
 epoch++;key='';closing=false;conceal();$('login').hidden=false;
 $('status').textContent=confirmed?'Session closed.':'Device closure unconfirmed. Stop editing on the device.'
}
function row(line,i){
 const li=document.createElement('li'),date=line.slice(0,10),time=line.slice(11,16),name=line.slice(17);
 li.textContent=date+' '+time+'   '+name+' ';
 function action(label,fn){let b=document.createElement('button');b.textContent=label;b.onclick=fn;li.append(b,' ')}
 action('Edit',()=>{if(busy)return;index=i;$('title').value=name;$('date').value=date;$('time').value=time;$('save').textContent='Save';$('title').focus()});
 action('Delete',()=>{if(!busy&&confirm('Delete this appointment?'))send('D'+i)});
 $('list').append(li)
}
async function send(op){
 if(busy)return;busy=true;const e=epoch;
 const controller=new AbortController(),deadline=setTimeout(()=>controller.abort(),10000);
 try{
  const r=await fetch('/agenda',{method:'POST',cache:'no-store',credentials:'omit',redirect:'error',signal:controller.signal,body:key+'\n'+op});
  if(e!==epoch)return;
  if(op==='X')return clearPage(r.status===204);
  if(!r.ok)throw Error();
  const lines=(await r.text()).split('\n');
  if(e!==epoch)return;
  key=lines.shift();
  if(key.length!==16)throw Error();
  if(closing)return;
  $('status').textContent=lines.shift();
  $('login').hidden=true;$('editor').hidden=false;$('list').replaceChildren();
  if($('status').textContent==='Saved')reset();
  lines.forEach(row);
  clearTimeout(timer);timer=setTimeout(clearPage,115000)
 }catch{clearPage()}finally{clearTimeout(deadline);busy=false;if(closing&&e===epoch)send('X')}
}
$('login').onsubmit=e=>{e.preventDefault();key=$('pin').value.toUpperCase();$('pin').value='';send('L')};
$('entry').onsubmit=e=>{e.preventDefault();send((index<0?'A':'E'+index)+'\n'+$('date').value+'T'+$('time').value+'\n'+$('title').value.trim())};
$('cancel').onclick=reset;$('lock').onclick=()=>{
 closing=true;conceal();$('status').textContent='Ending session...';
 if(!busy)send('X')
};
addEventListener('pagehide',()=>clearPage());
</script>)HTML";
}
