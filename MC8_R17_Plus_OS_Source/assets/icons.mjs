// Small line icons are used for controls, full-colour sprites for applications.
const paths = {
 lock:'M6 10h12q2 0 2 2v8q0 2-2 2H6q-2 0-2-2v-8q0-2 2-2zM8 10V6a4 4 0 0 1 8 0v4m-4 5v2',
 user:'M12 3a4 4 0 1 1 0 8 4 4 0 0 1 0-8M4 21v-2c0-6 16-6 16 0v2',

 search:'M20 20l-5-5 M17 10a7 7 0 1 1-14 0 7 7 0 1 1 14 0',
 plus:'M12 5v14 M5 12h14',minus:'M5 12h14',close:'M6 6l12 12 M18 6L6 18',
 left:'M15 5l-7 7 7 7',right:'M9 5l7 7-7 7',down:'M5 9l7 7 7-7',up:'M5 14l7-7 7 7 M12 7v14',
 'arrow-right':'M3 12h18m-7-7 7 7-7 7',send:'M21 3L3 10l7 3 3 8zM10 13L21 3',
 undo:'M3 10h11a6 6 0 0 1 0 12h-3 M8 5l-5 5 5 5',redo:'M21 10H10a6 6 0 0 0 0 12h3 M16 5l5 5-5 5',
 check:'M4 12l5 5L20 6',star:'M12 2l3 7 7 .5-5 5 1.5 7-6.5-3.7-6.5 3.7 1.5-7-5-5L9 9z',
 trash:'M3 6h18M9 6V3h6v3M5 6l1 15h12l1-15M10 10v7m4-7v7',
 download:'M4 15v5h16v-5M12 3v12m-5-5 5 5 5-5',upload:'M4 15v5h16v-5M12 15V3m-5 5 5-5 5 5',
 save:'M4 3h13l4 4v14H3V3h1M8 3v6h8V3M7 21v-8h10v8',
 folder:'M2 6q0-2 2-2h5l3 3h8q2 0 2 2v9q0 2-2 2H4q-2 0-2-2z',
 share:'M9 7l4-4 4 4M13 3v13M7 10H4v11h16V10h-2',
 play:'M6 4l13 8-13 8z',pause:'M8 5v14M16 5v14',
 refresh:'M20 10a8 8 0 1 0-1 7 M20 4v6h-6',
 max:'M5 5h14v14H5z',restore:'M4 8h12v12H4z M8 5V4h12v12h-1',
 full:'M3 9V3h6m6 0h6v6m0 6v6h-6m-6 0H3v-6',
 grid:'M4 4h6v6H4z M14 4h6v6h-6z M4 14h6v6H4z M14 14h6v6h-6z',
 list:'M4 6h1m4 0h11M4 12h1m4 0h11M4 18h1m4 0h11',
 home:'M2 11l10-8 10 8M5 9v11h5v-6h4v6h5V9',
 image:'M3 3h18v18H3zM3 17l6-6 4 4 3-3 5 5M17 8a1.5 1.5 0 1 1-3 0 1.5 1.5 0 0 1 3 0',
 file:'M5 3h9l5 5v13H5zM13 3v6h6M9 13h6M9 17h5',
 code:'M7 7l-5 5 5 5m10-10 5 5-5 5M14 3l-4 18',
 monitor:'M3 4h18v13H3z M8 21h8m-4-4v4',activity:'M2 12h5l3-9 4 18 3-9h5',
 cpu:'M5 5h14v14H5z M9 9h6v6H9z M9 2v3m6-3v3M9 19v3m6-3v3M2 9h3m-3 6h3m14-6h3m-3 6h3',
 ram:'M2 6h20v11H2zM6 10v3m4-3v3m4-3v3m4-3v3M5 17v2m4-2v2m6-2v2m4-2v2',
 controls:'M3 7h4m5 0h9M3 17h9m5 0h4M12 7a2.5 2.5 0 1 1-5 0 2.5 2.5 0 0 1 5 0M17 17a2.5 2.5 0 1 1-5 0 2.5 2.5 0 0 1 5 0',
 bell:'M10 20q2 3 4 0M6 10a6 6 0 0 1 12 0c0 4 1 5 2 7H4c1-2 2-3 2-7M12 2v2',
 more:'M5 12h.3M12 12h.3M19 12h.3',clock:'M21 12a9 9 0 1 1-18 0 9 9 0 0 1 18 0M12 7v5l3 2',
 edit:'M4 15L16 3l5 5L9 20l-6 1zM14 5l5 5',copy:'M9 9h12v12H9zM5 15H3V3h12v2',
 split:'M3 4h18v16H3zM12 4v16',cut:'M4 20l16-16M4 4l5 5m6 6 5 5',
 book:'M12 6Q7 3 2 5v14q5-2 10 1 5-3 10-1V5q-5-2-10 1v14',
 menu:'M4 6h16M4 12h16M4 18h16',terminal:'M4 5l7 7-7 7m9 0h7',
 info:'M21 12a9 9 0 1 1-18 0 9 9 0 0 1 18 0M12 11v5M12 7v.2',
 server:'M3 4h18v6H3zM3 14h18v6H3zM7 7h.1M7 17h.1',
 eye:'M2 12Q12-3 22 12 12 27 2 12M15 12a3 3 0 1 1-6 0 3 3 0 0 1 6 0',
};
export function icon(name,size=18){
 return `<svg class="line-icon" width="${size}" height="${size}" viewBox="0 0 24 24" aria-hidden="true" fill="none" stroke="currentColor" stroke-width="${name==='more'?3.5:1.8}" stroke-linejoin="round" stroke-linecap="round"><path d="${paths[name]||paths.grid}"/></svg>`;
}
export const logo='<svg viewBox="0 0 32 32" width="25" height="25" aria-hidden="true"><path fill="#c5afff" d="M16 1L29 8.5V16l-5-3V11L16 6l-8 5v10l8 5 8-5v-3l5 3v2.5L16 31 3 23.5v-15z"/><path fill="#9882ff" d="M11 9l4 2.5V14l6-3.5 8 5v5l-8-5-6 3.5v2.5L11 24z"/></svg>';

// The desktop sprites share a 24-unit grid and a two-tone midnight outline.
const dark='#1a133b',shade='#483676',ice='#fbf5ff',steel='#ada6db',pink='#ff789e',gold='#ffbf4b',mint='#53f7ba',violet='#a980ff';
const p=(color,d)=>`<path fill="${color}" d="${d}"/>`, r=(x,y,w,h,c)=>p(c,`M${x} ${y}h${w}v${h}h-${w}z`);
function box(x,y,w,h,c,s=1){
 return p(c,`M${x+s} ${y}h${w-2*s}v${s}h${s}v${h-2*s}h-${s}v${s}h-${w-2*s}v-${s}h-${s}v-${h-2*s}h${s}z`);
}
const frame=(a,b,c)=>box(1,2,22,20,dark,2)+box(2,3,20,18,b)+box(2,3,20,16,a)+r(3,3,18,1,c);
const folder=(a,b,c,d)=>p(dark,'M2 3h8v1h2v1h9v1h1v3h2v4h-1v4h-1v3h-1v1H2v-1H1v-5H0V5h1V4h1z')+
 p(b,'M2 4h8v1h1v1h9v1h1v4L2 18V14H1V5h1z')+r(2,4,7,1,c)+r(4,7,16,5,ice)+r(3,8,13,5,d)+
 p(a,'M4 10h7V9h2V8h9v2h1v2h-1v5h-1v2h-1v1H3v-1H2v-4h1v-4h1z')+
 p(c,'M3 11h1v-1h7V9h2V8h9v2h-9v1h-2v1H4v3H3z')+
 p(b,'M3 18h17v-3h1v-4h2v2h-1v4h-1v2h-1v1H3z')+r(5,13,4,1,c);
const page=box(4,1,16,22,dark)+box(5,2,14,20,steel)+r(5,2,13,18,ice)+r(7,5,9,1,shade)+r(7,8,8,1,steel)+r(7,11,9,1,steel)+r(7,14,6,1,steel);
const pencil=p(dark,'M9 16h1v-1h1v-1h1v-1h1v-1h1v-1h1v-1h1V9h1V8h1V7h3v1h1v1h1v3h-1v1h-1v1h-1v1h-1v1h-1v1h-1v1h-1v1h-1v1h-1v1h-2v1H8v-4h1z')+Array.from({length:10},(_,i)=>r(10+i,17-i,2,3,i>7?pink:i<2?'#ffeccd':gold)).join('')+r(9,20,1,1,shade);
const sparkle=(x,y,c)=>r(x-2,y,5,1,c)+r(x,y-2,1,5,c);
const computer=box(2,1,20,17,dark,2)+box(3,2,18,15,steel)+box(3,2,17,13,ice)+box(5,4,13,10,shade)+r(6,5,11,8,'#4d6ce6')+r(6,5,11,5,'#55b8ff')+p('#aef5ff','M6 5h6v1h-1v1h-1v1H9v1H8v1H6z')+r(7,6,2,1,ice)+r(16,15,2,1,'#078184')+box(1,18,22,5,dark)+r(2,19,20,3,steel)+r(2,19,19,1,ice)+r(4,20,9,1,shade)+r(18,20,2,1,shade);
let sprites={
 files:folder('#55bbff','#3474d7','#a4e8ff','#cee8ff'),documents:folder('#ad8aff','#7651d8','#e1ccff','#ddd2ff'),
 projects:folder('#ffbf57','#dc702b','#ffe798','#ffdb87'),downloads:folder('#50dfbb','#269eab','#a0ffec','#b4fff8'),
 system:computer,
 pictures:box(4,2,19,17,dark)+box(5,3,17,15,steel)+box(1,5,20,17,dark)+r(2,6,18,15,ice)+r(3,7,16,12,'#8266de')+r(3,10,16,8,pink)+box(12,8,5,5,'#ffe27e')+p('#5048b4','M3 15h2v-2h2v-2h3v2h2v2h3v-2h2v-1h2v7H3z')+p('#292965','M3 15h3v1h3v1h5v-2h3v-1h2v5H3z'),
 trash:box(4,5,16,18,dark)+r(5,7,14,14,steel)+r(6,8,10,13,ice)+r(8,10,1,9,steel)+r(11,10,1,9,steel)+r(14,10,1,9,steel)+box(9,1,6,4,dark)+r(10,2,4,1,steel)+box(2,3,20,5,dark)+r(3,4,18,3,steel)+r(4,4,14,2,ice),
 terminal:frame('#9699cc',shade,ice)+r(3,6,18,13,'#141634')+r(4,4,2,1,pink)+r(7,4,2,1,gold)+r(10,4,2,1,mint)+p(mint,'M5 8h2v1h1v1h1v1h1v2H9v1H8v1H7v1H5v-2h1v-1h1v-2H6v-1H5z')+r(11,14,6,2,mint),
 editor:page+pencil,
 notes:box(3,2,18,21,dark)+box(4,3,16,19,'#f39137')+r(4,4,15,16,'#ffe07c')+r(5,5,13,13,'#fff2bb')+r(7,9,9,1,'#da9758')+r(7,12,9,1,'#da9758')+r(7,15,6,1,'#da9758')+[6,11,16].map(x=>r(x,1,2,5,dark)+r(x,2,1,3,ice)).join(''),
 studio:frame('#6947ce','#422c91','#d7bfff')+r(3,6,18,12,'#31255f')+p('#60dfff','M8 8h2v2H9v1H8v2h1v1h1v2H8v-1H7v-1H6v-1H5v-2h1v-1h1V9h1z')+p('#ff9cca','M16 8h-2v2h1v1h1v2h-1v1h-1v2h2v-1h1v-1h1v-1h1v-2h-1v-1h-1V9h-1z')+p(ice,'M12 8h2v3h-1v3h-1v2h-2v-3h1v-3h1z'),
 monitor:frame(steel,shade,ice)+r(3,5,18,13,'#212449')+p(mint,'M3 12h4v-2h1V7h2v3h1v3h1v2h1v-4h2V9h1v2h1v1h4v2h-5v-1h-1v2h-1v2h-3v-2h-1v-3H9v1H8v1H3z'),
 calculator:box(3,1,18,22,dark)+box(4,2,16,20,'#7d72ba')+r(4,2,15,18,steel)+r(6,4,12,5,shade)+r(7,5,10,3,'#99ffda')+[0,1,2,3,4,5,6,7,8].map(i=>r(6+i%3*4,10+Math.floor(i/3)*3,3,2,i%3===2?'#ff9053':ice)).join(''),
 calendar:frame(ice,steel,ice)+r(2,3,20,5,'#ed5874')+r(3,3,18,1,'#ffb28b')+r(6,1,2,5,dark)+r(16,1,2,5,dark)+[0,1,2,3,4,5,6,7,8,9,10,11].map(i=>r(5+i%4*4,10+Math.floor(i/4)*3,2,2,i===6?'#ed5874':shade)).join(''),
 research:box(8,1,8,4,dark)+r(9,2,6,2,ice)+p(dark,'M9 4h6v6h1v2h2v2h2v2h1v2h1v4h-1v1H3v-1H2v-4h1v-2h1v-2h2v-2h2v-2h1z')+p('#c7edff','M10 5h4v6h1v2h2v2h2v2h1v2h1v2H3v-2h1v-2h1v-2h2v-2h2v-2h1z')+p('#0aacaa','M7 14h5v-1h4v2h2v2h1v2h1v2H4v-3h1v-2h2z')+r(7,15,10,4,mint)+r(6,17,3,3,mint)+r(8,16,2,2,ice)+r(12,14,2,1,ice)+r(14,18,1,1,ice)+r(11,6,1,6,ice)+sparkle(5,7,mint),
 assistant:box(2,5,20,16,dark,2)+r(11,2,2,4,dark)+box(10,1,4,4,pink)+box(3,6,18,14,'#92a6ec',2)+box(4,6,16,12,ice)+box(5,9,14,8,'#332860',2)+r(8,11,2,4,'#65fcea')+r(14,11,2,4,'#65fcea')+r(1,10,2,6,violet)+r(21,10,2,6,violet),
 apps:[0,1,2,3,4,5,6,7,8].map((i)=>box(2+i%3*7,2+Math.floor(i/3)*7,6,6,['#ff9b9d','#ffc861','#66e6c1','#6ddaff','#efeeff','#c197fe','#a69cff','#ec91df','#76a7ff'][i])).join(''),
};
const orb=(a,b,c)=>box(1,5,22,14,dark,2)+box(5,1,14,22,dark,2)+r(3,3,18,18,dark)+box(2,6,20,12,b,2)+box(6,2,12,20,b,2)+r(4,4,16,16,b)+box(3,5,16,12,a,2)+box(6,3,10,16,a,2)+r(5,5,5,4,c)+r(7,4,4,1,c)+r(4,7,1,4,c);
sprites.browser=orb('#35c2fa','#4e5fd5','#a6f4ff')+p('#205495','M6 4h1v5h3V4h1v5h5V4h1v5h4v1h-4v4h4v1h-4v4h-1v-4h-5v6h-1v-6H7v4H6v-4H3v-1h3v-4H3V9h3zM7 10v4h3v-4zM11 10v4h5v-4z')+r(5,6,3,1,ice)+r(8,5,2,1,ice);
sprites.nexus=p(dark,'M10 1h4v1h2v1h2v1h2v1h2v14h-2v1h-2v1h-2v1h-2v1h-4v-1H8v-1H6v-1H4v-1H2V5h2V4h2V3h2V2h2z')+
 p('#8051ed','M10 2h4v1h2v1h2v1h2v1h1v12h-2v1h-2v1h-2v1h-2v1h-2v-1H9v-1H7v-1H5v-1H3V6h1V5h2V4h2V3h2z')+p('#d9abff','M10 2h4v1h2v1h2v1h2v2h-3v1h-2v1H9V8H7V7H4V5h2V4h2V3h2z')+r(7,7,3,10,ice)+r(14,7,3,10,ice)+r(10,10,4,3,ice)+r(17,13,2,4,pink);
sprites.quantum=[0,60,120].map(a=>`<ellipse cx="12" cy="12" rx="10" ry="4" transform="rotate(${a} 12 12)" fill="none" stroke="#82eafa" stroke-width="1.5"/>`).join('')+box(10,10,4,4,ice);
sprites.omniverse=orb('#ff859e','#993d9d','#ffeaac')+p('#ffbf72','M1 15h4v2H2v2h6v-1h5v-1h4v-2h3v-2h2v-2h-2v-1h4v4h-2v2h-3v2h-4v1h-4v1H6v1H1z')+sparkle(20,4,ice);
sprites.paint=orb('#ffcc85','#ba6e55','#fff4b7')+box(4,10,4,4,'#ff4874')+box(8,5,4,4,'#8a4ac8')+box(14,5,4,4,'#39a9f6')+box(16,10,4,4,'#06af89')+box(9,14,5,4,dark)+p('#1d1741','M19 16h4v7h-8v-4h4z');
sprites.settings=Array.from({length:8},(_,i)=>`<g transform="rotate(${i*45},12,12)">${r(9,0,6,9,dark)+r(10,1,4,7,steel)}</g>`).join('')+box(4,4,16,16,steel,2)+r(7,4,10,2,ice)+r(5,6,3,6,ice)+box(7,7,10,10,shade,2)+box(9,9,6,6,dark)+r(9,14,6,1,ice);
sprites.exchange=folder('#f483a5','#c73876','#ffbccd','#f5dcf9');
sprites.tasks=page+p('#0aa787','M7 14h2v2h2v-2h2v-2h2v-2h2v4h-2v2h-2v2h-2v2H9v-2H7z');
sprites.moon=orb('#ffc769','#ef8853','#fff0a7')+sparkle(20,5,ice);
sprites.studiopro=sprites.studio;sprites.termpro=sprites.terminal;
sprites.nexuspro=sprites.nexus;sprites.labx=sprites.research;
sprites.world=sprites.omniverse;sprites.vxi=sprites.assistant;
sprites.termdash=sprites.monitor;sprites.guest=computer;
sprites.suite=orb('#976aed','#5137b9','#d9baff')+p('#fff2dc','M5 6h3v5h8V6h3v12h-3v-5H8v5H5z')+sparkle(19,4,ice);
sprites.chip=box(3,3,18,18,dark,2)+box(4,4,16,16,'#368476',2)+box(6,6,12,12,mint,1)+box(7,7,10,10,'#172d3f')+
 Array.from({length:4},(_,j)=>r(6+j*3,1,2,3,gold)+r(6+j*3,20,2,3,gold)+r(1,6+j*3,3,2,gold)+r(20,6+j*3,3,2,gold)).join('')+p(ice,'M9 10h1V9h1v6H9v-1h1v-3H9zM13 10h1V9h1v6h-2v-1h1v-3h-1z');
export function sprite(id,size=44){
 return `<svg class="sprite" viewBox="0 0 24 24" width="${size}" height="${size}" shape-rendering="crispEdges" aria-hidden="true">${sprites[id]||page}</svg>`;
}
