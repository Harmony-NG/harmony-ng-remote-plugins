// node gen_assets.mjs <folder with Inter-Medium.ttf, Inter-SemiBold.ttf and Inter-Bold.ttf> <Chromium>:
// draws the app's letters and icons and writes assets.h next to this file
import {writeFileSync,readFileSync,rmSync} from 'fs'; import {execFileSync} from 'child_process'; import {dirname} from 'path'; import {fileURLToPath} from 'url';
const D=dirname(fileURLToPath(import.meta.url)); const [,,FONTS,CH]=process.argv; const FD=FONTS+'/'; const ff=(w,f)=>`@font-face{font-family:I;font-weight:${w};src:url(data:font/ttf;base64,${readFileSync(FD+f).toString('base64')})}`;
const C={cream:'#F6EAD6',gold:'#F5C84B',sky:'#7CCBFA',violet:'#C3AEFF',coral:'#FF8A7A',green:'#6FDC9A',white:'#FFFFFF'};
const G={play:['M7 4.500v15l12-7.500z'],shuffle:['M3 17.500h3.500L16 6.500h4.500M17.500 3.500l3 3-3 3','M3 6.500h3.500l2.500 2.900M13.500 14.600l2.500 2.900h4.500M17.500 14.500l3 3-3 3'],repeat:['M4 11V9a3 3 0 0 1 3-3h13M17 3l3 3-3 3','M20 13v2a3 3 0 0 1-3 3H4M7 15l-3 3 3 3'],
 radio:['M4 9h16a1.500 1.500 0 0 1 1.500 1.500v8A1.500 1.500 0 0 1 20 20H4a1.500 1.500 0 0 1-1.500-1.500v-8A1.500 1.500 0 0 1 4 9zM6 9l11-5','M8 12.300a2.200 2.200 0 1 0 .01 0M14 13h4M14 16.500h4'],
 speaker:['M7 3h10a1.500 1.500 0 0 1 1.500 1.500v15A1.500 1.500 0 0 1 17 21H7a1.500 1.500 0 0 1-1.500-1.500v-15A1.500 1.500 0 0 1 7 3z','M12 11.200a3.200 3.200 0 1 0 .01 0M12 6.500h.01'],list:['M10 6h11M10 12h11M10 18h11','M4 6h.01M4 12h.01M4 18h.01'],
 disc:['M12 3a9 9 0 1 0 .01 0','M12 9.500a2.500 2.500 0 1 0 .01 0'],artist:['M12 4a4 4 0 1 0 .01 0','M4.500 20.500c.8-4 3.700-6 7.500-6s6.700 2 7.500 6'],genre:['M9 18V5.500l11-2V16','M6.500 15.500a2.500 2.500 0 1 0 .01 0M17.500 13.500a2.500 2.500 0 1 0 .01 0'],
 add:['M4 7h10M4 12h7M4 17h7','M17 12v8M13 16h8'],after:['M4 6h16M4 18h16','M4 12h9M11 9l3 3-3 3'],ctl:['M12 3.500a8.500 8.500 0 1 0 .01 0','M8.500 12.200l2.500 2.500 4.700-5.200'],chev:['M9 5.500l6.500 6.500L9 18.500'],heart:['M12 20C5 15.300 3 12 3 8.800A4.700 4.700 0 0 1 12 7a4.700 4.700 0 0 1 9 1.800C21 12 19 15.300 12 20z'],apps:['M4 4h6v6H4zM14 14h6v6h-6z','M14 4h6v6h-6zM4 14h6v6H4z']};
G.clock=['M12 3.500a8.500 8.500 0 1 0 .01 0','M12 7.500V12l3 2'];G.star=['M12 3.500l2.600 5.400 5.900.8-4.300 4.100 1 5.900-5.200-2.900-5.200 2.900 1-5.900-4.300-4.100 5.900-.8z'];
const icon=(n,s,a,b,w=2)=>`<svg width="${s}" height="${s}" viewBox="0 0 24 24">${G[n].map((d,i)=>`<path d="${d}" fill="none" stroke="${i?b:a}" stroke-width="${w}" stroke-linecap="round" stroke-linejoin="round"/>`).join('')}</svg>`;
const ascii=[...Array(95)].map((_,i)=>32+i), range=(a,b)=>[...Array(b-a+1)].map((_,i)=>a+i), latin=range(160,255),
 // names of music: Latin with its accents, Greek, Cyrillic, dashes, quotes and the three dots of a cut name
 name=[...ascii,...latin,...range(0x100,0x17F),...range(0x218,0x21B),0x386,...range(0x388,0x38A),0x38C,...range(0x38E,0x3A1),...range(0x3A3,0x3CE),...range(0x400,0x45F),0x490,0x491,...range(0x1E80,0x1E85),0x1E9E,...range(0x1EA0,0x1EF9),0x2010,0x2013,0x2014,0x2018,0x2019,0x201C,0x201D,0x201E,0x2022,0x2026];
const F=[['F12',12,500,ascii],['F12S',12,600,ascii],['F13',13,500,name],['F13B',13,700,ascii],['F15',15,600,name],['F16B',16,700,name]];
const w=C.white,v=C.violet,c=C.cream,I=[];
const put=(k,n,s,a,b,t)=>I.push([k,s,icon(n,s,a,b,t)]);
for(const n of ['play','speaker','list'])put('tab_'+n,n,20,w,w,2.2);
for(const n of ['shuffle','repeat','list']){put(n+'_on',n,24,v,c,2.1);put(n+'_off',n,24,w,w,2.1)}
put('speaker','speaker',28,v,c);put('ctl','ctl',28,C.green,c);
put('list','list',28,c,v);put('disc','disc',28,v,c);put('artist','artist',28,C.gold,c);
put('heart','heart',28,C.coral,c);
put('chev','chev',16,w,w,2.4);
put('act_play','play',26,C.green,c);put('act_queue','add',26,v,c);
put('no_cover','disc',44,w,w,1.4);
put('clock','clock',28,c,v);put('star','star',28,C.gold,c);I.push(['logo',21,`<svg width="21" height="21" viewBox="0 0 24 24"><path fill="#fff" d="M12 0C5.4 0 0 5.4 0 12s5.4 12 12 12 12-5.4 12-12S18.66 0 12 0zm5.521 17.34c-.24.359-.66.48-1.021.24-2.82-1.74-6.36-2.101-10.561-1.141-.418.122-.779-.179-.899-.539-.12-.421.18-.78.54-.9 4.56-1.021 8.52-.6 11.64 1.32.42.18.479.659.301 1.02zm1.44-3.3c-.301.42-.841.6-1.262.3-3.239-1.98-8.159-2.58-11.939-1.38-.479.12-1.02-.12-1.14-.6-.12-.48.12-1.021.6-1.141C9.6 9.9 15 10.561 18.72 12.84c.361.181.54.78.241 1.2zm.12-3.36C15.24 8.4 8.82 8.16 5.16 9.301c-.6.179-1.2-.181-1.38-.721-.18-.601.18-1.2.72-1.381 4.26-1.26 11.28-1.02 15.721 1.621.539.3.719 1.02.419 1.56-.299.421-1.02.599-1.559.3z"/></svg>`]);
const page=`<!doctype html><meta charset=utf-8><style>${ff(500,'Inter-Medium.ttf')+ff(600,'Inter-SemiBold.ttf')+ff(700,'Inter-Bold.ttf')}</style><pre id=o>wait</pre><script>
const F=${JSON.stringify(F)},I=${JSON.stringify(I)};(async()=>{await Promise.all([500,600,700].map(w=>document.fonts.load(w+' 20px I')));const out={f:[],i:[]};
const box=(d,w,h)=>{let x0=w,y0=h,x1=-1,y1=-1;for(let y=0;y<h;y++)for(let x=0;x<w;x++)if(d[(y*w+x)*4+3]>7){x0=Math.min(x0,x);x1=Math.max(x1,x);y0=Math.min(y0,y);y1=Math.max(y1,y)}return x1<0?[0,0,0,0]:[x0,y0,x1-x0+1,y1-y0+1]};
for(const [n,px,w,cs] of F){const c=document.createElement('canvas');c.width=c.height=px*2+8;const g=c.getContext('2d',{willReadFrequently:true});g.font=w+' '+px+'px I';const gl=[];for(const u of cs){g.clearRect(0,0,c.width,c.height);g.fillStyle='#fff';const s=String.fromCharCode(u);g.fillText(s,8,px+8);const d=g.getImageData(0,0,c.width,c.height).data;const [x,y,W,H]=box(d,c.width,c.height);const a=[];for(let j=0;j<H;j++)for(let i=0;i<W;i++)a.push(d[((y+j)*c.width+x+i)*4+3]);gl.push([u,Math.round(g.measureText(s).width*16),x-8,y-px-8,W,H,a])}out.f.push([n,px,gl])}
for(const [n,s,svg] of I){const im=new Image();im.src='data:image/svg+xml,'+encodeURIComponent(svg.replace('<svg','<svg xmlns="http://www.w3.org/2000/svg"'));await im.decode();const c=document.createElement('canvas');c.width=c.height=s;const g=c.getContext('2d',{willReadFrequently:true});g.drawImage(im,0,0,s,s);const d=g.getImageData(0,0,s,s).data;const [x,y,W,H]=box(d,s,s);const a=[];for(let j=0;j<H;j++)for(let i=0;i<W;i++){const k=((y+j)*s+x+i)*4;a.push([d[k],d[k+1],d[k+2],d[k+3]])}out.i.push([n,x,y,W,H,a])}
o.textContent=JSON.stringify(out)})()</script>`;
writeFileSync(D+'/_a.html',page);
const dom=execFileSync(CH,['--headless=new','--no-sandbox','--disable-gpu','--disable-lcd-text','--virtual-time-budget=20000','--dump-dom','file://'+D+'/_a.html'],{maxBuffer:1<<28,stdio:['ignore','pipe','ignore']}).toString(); rmSync(D+'/_a.html');
const O=JSON.parse(dom.match(/<pre id="o">(.*?)<\/pre>/s)[1]);
let bits=[],h='/* Written by gen_assets.mjs: letters of Inter (SIL Open Font License 1.1) and the app\'s own icons */\n#ifndef RA_ASSETS_H\n#define RA_ASSETS_H\n#include <stdint.h>\n\n'
+'typedef struct { uint16_t code, adv; int8_t x, y; uint8_t w, h; uint32_t at; } ra_glyph_t; /* adv in 1/16 px; y from the baseline; at: half bytes */\ntypedef struct { const ra_glyph_t *g; int n; } ra_font_t;\ntypedef struct { uint8_t x, y, w, h; uint32_t at; } ra_icon_t; /* at: pixels in ICON_RGB and ICON_A */\n\n', st='';
for(const [n,,gl] of O.f){st+=`static const ra_glyph_t ${n}_G[] = {\n`;for(const [u,adv,x,y,w,hh,a] of gl){st+=`{${u},${adv},${x},${y},${w},${hh},${bits.length}},`;for(const v of a)bits.push(Math.round(v/17))}st+=`\n};\nstatic const ra_font_t ${n} = { ${n}_G, ${gl.length} };\n`}
if(bits.length&1)bits.push(0); const by=[];for(let i=0;i<bits.length;i+=2)by.push(bits[i]<<4|bits[i+1]);
const lines=a=>{let s='';for(let i=0;i<a.length;i+=24)s+=a.slice(i,i+24).join(',')+',\n';return s};
const rgb=[],al=[];let ic='';const names=[];for(const [n,x,y,w,hh,a] of O.i){names.push(n);ic+=`{${x},${y},${w},${hh},${al.length}},\n`;for(const [r,g,b,v] of a){rgb.push(v?((r>>3)<<11)|((g>>2)<<5)|(b>>3):0);al.push(v)}}
h+='static const uint8_t GLYPH_A[] = {\n'+lines(by)+'};\n'+st+'\nenum { '+names.map(n=>'IC_'+n.toUpperCase()).join(', ')+' };\nstatic const ra_icon_t ICONS[] = {\n'+ic+'};\nstatic const uint16_t ICON_RGB[] = {\n'+lines(rgb)+'};\nstatic const uint8_t ICON_A[] = {\n'+lines(al)+'};\n#endif\n';
writeFileSync(D+'/assets.h',h); console.log('glyph bytes',by.length,'icon pixels',al.length);
