"use strict";
const $ = id => document.getElementById(id);
const limit = 262144, prefix = "mc8r18.document.", encoder = new TextEncoder();
const csvHeader = "tick,node,channel,raw_q16_16";
let reference=null, diff=false;
let baseline = "", initialName = "notes.txt", libraryKey = null, run = null;
function message(text, warning=false){
  $("status").textContent = text;
  $("status").classList.toggle("warn", warning);
}
function view(i) {
  ["edit","study","saved"].forEach((id,j) => $(id).hidden = i!==j);
  ["notes","chip","shelf"].forEach((id,j) => $(id).setAttribute("aria-pressed", String(i===j)));
  $("title").textContent = ["Text workspace","M14 inspector","Local library"][i];
  if(i===2) list();
}
$("notes").onclick = () => {view(0); message("Save here keeps a browser copy. Download exports a file.");};
$("chip").onclick = () => {view(1); message("Open a full M14 binary or CSV export.");};
$("shelf").onclick = () => {view(2); message("Select a saved note to edit it.");};
$("theme").onclick = () => {
  $("theme").textContent = document.body.classList.toggle("light") ? "☾" : "☼";
};
function safeName(name) {
  const normalized = name.toLowerCase().trim().replace(/[^a-z0-9._-]/g, "_")
     .replace(/^[.]+/,"").slice(0,42).replace(/[.]+$/,"");
  return normalized || "notes.txt";
}
function changed() {return $("body").value!==baseline || $("name").value!==initialName;}
function discard() {return !changed() || confirm("Replace the current unsaved text?");}
function meter() {
  const n = encoder.encode($("body").value).length;
  $("meter").textContent = n.toLocaleString()+" bytes · "+$("body").value.split("\n").length+" lines";
  $("state").textContent = n>limit ? "Over limit" : changed() ? "Unsaved" : libraryKey ? "Saved here" : "Ready";
  $("state").classList.toggle("dirty",changed());
}
function note(name, text, fromLibrary=false) {
  if(!discard()) return;
  initialName = $("name").value = safeName(name);
  $("body").value = text;
  baseline = $("body").value;
  libraryKey = fromLibrary ? prefix+initialName : null;
  view(0); meter(); message("Editing "+initialName+".");
}
function action(fn) {
  try {fn();} catch(e) {message("Browser storage unavailable or full. Download a copy instead.",true);}
}
function list() {
  const entries = $("list");
  entries.replaceChildren();
  action(() => {
    const keys = Object.keys(localStorage).filter(k=>k.startsWith(prefix)).sort();
    if(!keys.length) {entries.textContent="No saved text yet.";return;}
    for(const key of keys) {
      const line=document.createElement("div"),open=document.createElement("button"),remove=document.createElement("button");
      const name=key.slice(prefix.length);
      line.className="row";open.className="open";remove.className="remove";
      open.textContent=name;remove.textContent="Delete";
      open.onclick=()=>action(()=> {
        const text=localStorage.getItem(key);
        if(text===null || encoder.encode(text).length>limit) return message("Copy unavailable.",true);
        note(name,text,true);
      });
      remove.onclick=()=>action(()=>{
        if(confirm("Delete the browser copy of "+name+"?")){
          localStorage.removeItem(key);
          if(libraryKey===key){libraryKey=null;meter();}
          list();message("Deleted "+name+" from this browser.");
        }
      });
      line.append(open, remove);entries.append(line);
    }
  });
}
function download(name,content,mime="text/plain") {
  const blob = new Blob([content], {type:mime+";charset=utf-8"});
  const url = URL.createObjectURL(blob);
  const a = document.createElement("a");
  a.href=url; a.download=safeName(name); document.body.append(a);a.click();a.remove();
  setTimeout(()=>URL.revokeObjectURL(url),10000);
  message("Download requested for "+a.download+".");
}
$("body").oninput = $("name").oninput = meter;
$("new").onclick=()=>note("notes.txt","");
$("save").onclick=()=>action(()=>{
  const name=safeName($("name").value),text=$("body").value,key=prefix+name;
  if(encoder.encode(text).length>limit)return message("Text exceeds 256 KiB.",true);
  const old=localStorage.getItem(key);
  if(old!==null && (key!==libraryKey || old!==baseline) && !confirm("Replace the existing browser copy of "+name+"?")) return;
  localStorage.setItem(key,text);
  initialName=$("name").value=name;baseline=text;libraryKey=key;
  meter();message("Saved "+name+" in this browser.");
});
$("download").onclick=()=>{
  const text=$("body").value;
  if(encoder.encode(text).length>limit)return message("Text exceeds 256 KiB.",true);
  download($("name").value,text);
};
window.addEventListener("beforeunload",e=>{if(changed()){e.preventDefault();e.returnValue="";}});
window.addEventListener("keydown",e=>{
  if(!$("edit").hidden && (e.ctrlKey||e.metaKey) && e.key.toLowerCase()==="s"){
    e.preventDefault();$("save").click();
  }
});
function check(ok) {if(!ok)throw new Error("Invalid or incomplete M14 file. Export the full run from F2.");}
function binary(bytes) {
  const modern=bytes.length===131856, cols=modern?32:16, lanes=cols*2;
  check(modern||bytes.length===32848);
  const data=new DataView(bytes.buffer),u32=i=>data.getUint32(i,true);
  check([77,49,modern?52:51,1,cols,lanes].every((v,i)=>v===bytes[i]));
  check((bytes[7]&(modern?127:255))<lanes);
  const end=bytes.length-4;
  let tag=2166136261;
  for(let i=0;i<end;i++)tag=Math.imul(tag^bytes[i],16777619)>>>0;
  check(tag===u32(end));
  const links=[],seen=new Set(),words=new Int32Array(16*cols*lanes);
  const step=modern?6:4;
  for(let j=12+4*words.length;j<end;j+=step) {
    const a=modern?data.getUint16(j,true):bytes[j],b=modern?data.getUint16(j+2,true):bytes[j+1],g=bytes[j+step-2];
    check(!bytes[j+step-1] && g<=17 && g!==9 && a<16*cols && b<16*cols);
    if(!g){check(!a&&!b);continue;}
    check(a!==b&&!seen.has(512*a+b));
    seen.add(512*a+b);
    links.push("Node "+a+" → "+b+"   ·   gain "+(g-9));
  }
  for(let i=0;i<words.length;i++)words[i]=data.getInt32(12+4*i,true);
  return {words,tick:u32(8),chosen:bytes[6]+(bytes[7]>>7)*256,links};
}
function csv(text) {
  const rows=text.trimEnd().split(/\r?\n/);
  check((rows.length===8193||rows.length===32769)&&rows[0]===csvHeader);
  const words=new Int32Array(rows.length-1),lanes=words.length===8192?32:64;
  let tick;
  for(let i=0;i<words.length;i++){
    const line=rows[i+1];
    check(/^\d{1,10},\d{1,3},\d{1,2},-?\d{1,10}$/.test(line));
    const [t,n,k,w]=line.split(",").map(Number);
    if(!i)tick=t;
    check(t===tick&&t<=4294967295&&n===Math.floor(i/lanes)&&k===i%lanes&&w===(w|0));
    words[i]=w;
  }
  return {words,tick,links:null};
}
$("pin").onclick=()=>{
  reference={name:run.name,tick:run.tick,words:run.words};
  diff=false;
  inspect(run.name,run);
};
$("delta").onclick=()=>{
  if(!reference||run.words.length!==reference.words.length)return;
  diff=!diff;
  const selected=run.node;
  inspect(run.name,run);
  choose(selected);
};
function inspect(name,record) {
  run=record;
  run.name=name;
  run.cols=run.words.length===8192?16:32;
  run.lanes=run.cols*2;run.nodes=run.cols*16;
  const match=reference&&reference.words.length===run.words.length;
  if(!match)diff=false;
  $("delta").disabled=!match;
  $("delta").textContent=diff?"Raw values":"Difference";
  $("ref").textContent=reference?("Reference · "+reference.name+" · tick "+reference.tick+(match?"":" · different grid")):"";
  $("shape").textContent=run.cols+" × 16"+(diff?" · delta":"");
  $("grid").width=run.cols*48;
  $("node").max=run.nodes-1;
  run.view=diff?Array.from(run.words,(x,i)=>x-reference.words[i]):run.words;
  run.peaks=Array.from({length:run.nodes},(_,n)=>{
    let value=0;
    for(let i=0;i<run.lanes;i++)value=Math.max(value,Math.abs(run.view[n*run.lanes+i]));
    return value;
  });
  run.max=Math.max(...run.peaks);run.strongest=run.peaks.indexOf(run.max);
  $("runname").textContent=name;
  $("tick").textContent="Tick "+record.tick;
  $("stats").textContent=run.peaks.filter(p=>p>=16384).length+" active nodes";
  $("scale").textContent="Peak "+(run.max/65536).toFixed(3);
  $("linkCount").textContent=run.links?run.links.length+" directed links":"Topology unavailable in CSV";
  $("links").textContent=run.links?run.links.join("\n")||"No added links.":"Open the original .bin run for link details.";
  $("empty").hidden=true;$("inspection").hidden=false;
  view(1);
  choose(record.chosen??run.strongest);
  message("Tap a node to inspect its channels.");
}
function choose(n){
  if(!run)return;
  n=Math.max(0,Math.min(Math.trunc(n)||0,run.nodes-1));
  run.node=n;
  $("node").value=n;
  $("nodeTitle").textContent="Node "+n;
  const ctx=$("grid").getContext("2d");
  ctx.clearRect(0,0,run.cols*48,768);
  for(let i=0;i<run.nodes;i++){
    const x=(i%run.cols)*48,y=Math.floor(i/run.cols)*48;
    const v=Math.sqrt(run.peaks[i]/Math.max(run.max,1));
    const stops=[[36,51,81],[84,122,212],[96,239,186]],u=v<0.5?0:1;
    const mix=stops[u].map((c,k)=>Math.round(c+(stops[u+1][k]-c)*(2*v-u)));
    ctx.fillStyle="rgb("+mix.join(",")+")";
    ctx.fillRect(x+2,y+2,44,44);
    if(i===n){ctx.strokeStyle="#ffd67b";ctx.lineWidth=6;ctx.strokeRect(x+4,y+4,40,40);}
  }
  const holder=$("channels");holder.replaceChildren();
  for(let i=0;i<run.lanes;i++){
    const v=run.view[n*run.lanes+i];
    const line=document.createElement("div");line.className="row";
    for(const t of ["C"+i,v,(v/65536).toFixed(5)]){
      const item=document.createElement("span");item.textContent=String(t);line.append(item);
    }
    holder.append(line);
  }
}
$("grid").onclick=e=>{
  const b=e.currentTarget.getBoundingClientRect();
  choose(run.cols*Math.floor(16*(e.clientY-b.top)/b.height)+Math.floor(run.cols*(e.clientX-b.left)/b.width));
};
$("grid").onkeydown=e=>{
  const d={ArrowLeft:-1,ArrowRight:1,ArrowUp:-run.cols,ArrowDown:run.cols}[e.key];
  if(d){e.preventDefault();choose(run.node+d);}
};
$("prev").onclick=()=>choose((run.node+run.nodes-1)%run.nodes);
$("next").onclick=()=>choose((run.node+1)%run.nodes);
$("peak").onclick=()=>choose(run.strongest);
$("node").onchange=e=>choose(Number(e.target.value));
$("example").onclick=()=>{
  const words=new Int32Array(32768);
  for(let n=0;n<512;n++){
    const distance=Math.hypot(n%32-15.5,Math.floor(n/32)-7.5);
    for(let i=0;i<64;i++){
      words[n*64+i]=Math.round(65536*Math.sin(distance*0.91+i/8)*Math.exp(-distance*0.13));
    }
  }
  inspect("Sample wave",{words,tick:0,links:[]});
  message("Generated sample data. Open a file to inspect a Solo run.");
};
$("csv").onclick=()=>{
  const lines=[csvHeader];
  for(let i=0;i<run.words.length;i++)lines.push([run.tick,Math.floor(i/run.lanes),i%run.lanes,run.words[i]].join(","));
  download((run.cols===32?"m14-":"m13-")+run.tick+".csv",lines.join("\n")+"\n","text/csv");
};
$("pick").onclick=()=>$("file").click();
$("file").onchange=async e=>{
  const file=e.target.files[0];e.target.value="";
  if(!file)return;
  if(file.size>1048576)return message("Open data up to 1 MiB or text up to 256 KiB.",true);
  try {
    const bytes=new Uint8Array(await file.arrayBuffer());
    if(/\.bin$/i.test(file.name)||(bytes.length===32848||bytes.length===131856)&&bytes[0]===77&&bytes[3]===1) {
      inspect(file.name,binary(bytes));return;
    }
    if(bytes.length>limit&&bytes[0]!==116)return message("Text exceeds 256 KiB.",true);
    if(bytes.includes(0))throw new Error("Open UTF-8 text or a saved M14 run.");
    const text=new TextDecoder("utf-8",{fatal:true}).decode(bytes);
    if(text.startsWith(csvHeader)){inspect(file.name,csv(text));return;}
    if(bytes.length>limit)return message("Text exceeds 256 KiB.",true);
    note(file.name,text);
  } catch(err) {
    message(err instanceof TypeError?"Use a UTF-8 text file or an M14 run.":err.message,true);
  }
};
meter();
