/* Offline UI handler test with a minimal in-memory DOM adapter in Node 18+. */
"use strict";
const fs = require("node:fs");
const assert = require("node:assert/strict");
const nodes = {},html=fs.readFileSync(__dirname+"/index.html","utf8");
const mock = () => ({
  textContent:"", value:"", hidden:false, className:"", 
  append(...items){this.children.push(...items);},
  children:[], replaceChildren(){this.children=[];},
  getContext(){return {clearRect(){},fillRect(){},strokeRect(){}};},
  getBoundingClientRect(){return {width:320,height:320,left:0,top:0};},
  classList:{toggle(){}}, setAttribute(){}, remove(){},
  click(){if(this.onclick)return this.onclick();}
});
for(const m of html.matchAll(/ id="(\w+)"/g))nodes[m[1]]=mock();
nodes.name.value="notes.txt";
global.document = {
  getElementById(id){assert.ok(nodes[id],id);return nodes[id];},
  body:mock(), createElement:mock
};
global.window={ addEventListener(){} };
global.confirm=()=>true;
global.localStorage=Object.create({
  getItem(key){return this[key]??null;},
  setItem(key,value){this[key]=value;},
  removeItem(key){delete this[key];}
});
let downloaded;
URL.createObjectURL=b=>{downloaded=b;return "blob:local";};
global.setTimeout = () => 1;
require("./app.js");
async function open(name,b) {
  await nodes.file.onchange({target:{files:[{name,size:b.length,arrayBuffer:async()=>Uint8Array.from(b).buffer}]}});
}
(async()=>{
  nodes.name.value='Hello Test.txt';
  nodes.body.value='A first line.\nA second line.';
  nodes.body.oninput();
  nodes.save.click();nodes.new.click();nodes.shelf.click();
  assert.equal(nodes.list.children.length,1);
  nodes.list.children[0].children[0].click();
  assert.equal(nodes.name.value,"hello_test.txt");
  assert.equal(nodes.body.value,"A first line.\nA second line.");
  nodes.download.click();assert.equal(await downloaded.text(),nodes.body.value);
  await open("sample.txt",Buffer.from("copy test"));
  assert.equal(nodes.body.value,"copy test");
  await open("large.txt",Buffer.alloc(262145));
  assert.equal(nodes.body.value,"copy test");
  assert.match(nodes.status.textContent,/256/);
  nodes.chip.click();nodes.example.click();nodes.peak.click();
  assert.equal(nodes.channels.children.length,64);
  const raw=fs.readFileSync(process.argv[2]);
  const chosen=raw[6]+(raw[7]>>7)*256, lanes=raw[5], count=lanes===64?32768:8192;
  await open("run1.bin",raw);
  assert.equal(nodes.tick.textContent,"Tick "+raw.readUInt32LE(8));
  assert.equal(nodes.node.value,chosen);
  nodes.next.click();assert.equal(nodes.node.value,(chosen+1)%(lanes*8));
  nodes.prev.click();assert.equal(nodes.node.value,chosen);
  nodes.grid.onclick({currentTarget:nodes.grid,clientX:2,clientY:2});
  assert.equal(nodes.node.value,0);
  nodes.csv.click();
  const csv=Buffer.from(await downloaded.arrayBuffer());
  const rows=csv.toString().trimEnd().split("\n");
  assert.equal(rows.length,count+1);
  for(let i=0;i<count;i++){
    const expected=[raw.readUInt32LE(8),Math.floor(i/lanes),i%lanes,raw.readInt32LE(12+i*4)].join(",");
    assert.equal(rows[i+1],expected);
  }
  await open("exact.csv",csv);assert.equal(nodes.runname.textContent,"exact.csv");
  nodes.pin.click();
  nodes.delta.click();
  assert.equal(nodes.stats.textContent,"0 active nodes");
  nodes.delta.click();
  raw[10]^=1;
  await open("corrupt.bin",raw);assert.equal(nodes.runname.textContent,"exact.csv");
  assert.match(nodes.status.textContent,/Invalid/);
  await open("short.csv",csv.slice(0,900));assert.match(nodes.status.textContent,/Invalid/);
  console.log("PASS JS handler simulation for editor, local storage, file limits, heatmap selection, "+count+" exact CSV words and corruption rejection");
})().catch(e=>{console.error(e);process.exitCode=1;});
