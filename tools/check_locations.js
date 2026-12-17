const fs = require('node:fs');
const vm = require('node:vm');
const assert = require('node:assert/strict');
const page = fs.readFileSync('firmware/src/boards/touch349/gadget/SettingsPage.cpp','utf8');
const js = page.split('<script>')[1].split('</script>')[0];
new vm.Script(js);
const controls = {};
const $ = key => controls[key] ||= {value:'town', appendChild(item){this.items.push(item)}, items:[]};
const queue = [];
const context = { $, S:{lang:'en'}, TextDecoder, TextEncoder, AbortController, setTimeout, clearTimeout,
  fetch:()=>new Promise(resolve=>queue.push(resolve)), w:key=>key, document:{createElement:()=>({})},
  render(){}, dirty(){} };
vm.runInNewContext(js.slice(js.indexOf('let searchId'),js.indexOf("$('#city-q').onkeydown")),context);
(async()=>{
  assert(!context.validPlace('test\nlat=0',1,2));
  assert(!context.validPlace('x'.repeat(49),1,2));
  assert(!context.validPlace('X',NaN,2));
  assert(!context.validPlace('X',1,-181));
  await assert.rejects(context.places(new Response('x'.repeat(16385))));
  await assert.rejects(context.places(new Response('{')));
  await assert.rejects(context.places(new Response('',{status:500})));
  const town = {name:'Town',latitude:10,longitude:10};
  const rows = [town,{...town,admin1:'Elsewhere'},...Array(7).fill(town)];
  const data = ()=>new Response(JSON.stringify({results:rows}));
  assert.equal((await context.places(data())).length,6);
  const old = $('#city-go').onclick(), latest = $('#city-go').onclick();
  queue[1](data()); await latest;
  queue[0](data()); await old;
  const items = $('#city-res').items;
  assert.equal(items.length,6);
  assert.notEqual(items[0].textContent,items[1].textContent);
  assert(!context.S.city);
  items[1].onclick();
  assert.equal(context.S.city,'Town');
  console.log('Location bounds, errors, ordering and explicit choice passed.');
})().catch(err=>{console.error(err); process.exitCode=1;});
