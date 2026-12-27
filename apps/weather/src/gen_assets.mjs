// node gen_assets.mjs <folder with Inter-Medium.ttf, Inter-SemiBold.ttf and Inter-Bold.ttf> <Chromium>:
// draws the app's letters and icons and writes assets.h next to this file
import {writeFileSync,readFileSync,rmSync} from 'fs'; import {execFileSync} from 'child_process'; import {dirname} from 'path'; import {fileURLToPath} from 'url';
const D=dirname(fileURLToPath(import.meta.url)); const [,,FONTS,CH]=process.argv; const FD=FONTS+'/'; const ff=(w,f)=>`@font-face{font-family:I;font-weight:${w};src:url(data:font/ttf;base64,${readFileSync(FD+f).toString('base64')})}`;
const C={cream:'#F6EAD6',gold:'#F5C84B',sky:'#7CCBFA',violet:'#C3AEFF',coral:'#FF8A7A',white:'#FFFFFF'};
const CL='M7 18.5h10.3a4 4 0 0 0 .7-7.94 6 6 0 0 0-11.4-1.3A4.7 4.7 0 0 0 7 18.5z';
const MO='M19.6 14.6A8.2 8.2 0 1 1 10.2 4.2a6.6 6.6 0 0 0 9.4 10.4z';
let uid=0;
function icon(n,s,w=2,extra=''){const st=(c,k=1)=>`fill="none" stroke="${c}" stroke-width="${w*k}" stroke-linecap="round" stroke-linejoin="round"`;
 const P=(d,c,k)=>`<path d="${d}" ${st(c,k)}/>`; const cloud=(dy=0,c=C.cream)=>`<g transform="translate(0 ${dy})">${P(CL,c)}</g>`;
 const behind=(b)=>{const i='m'+uid++;return `<mask id="${i}"><rect x="-2" y="-2" width="28" height="28" fill="#fff"/><g transform="translate(0 1.8)"><path d="${CL}" fill="#000" stroke="#000" stroke-width="${w+2.2}"/></g></mask><g mask="url(#${i})">${b}</g>`+cloud(1.8)};
 const rays=(x,y,r,l,c,ks=[0,1,2,3,4,5,6,7])=>P(ks.map(k=>{const a=k*Math.PI/4,cs=Math.cos(a),sn=Math.sin(a);return `M${(x+cs*r).toFixed(2)} ${(y+sn*r).toFixed(2)}L${(x+cs*(r+l)).toFixed(2)} ${(y+sn*(r+l)).toFixed(2)}`}).join(''),c);
 const drops=(xs,c,l=3)=>P(xs.map(x=>`M${x} 18.2l${-l*.35} ${l}`).join(''),c);
 const flake=xs=>xs.map(([x,y])=>`<circle cx="${x}" cy="${y}" r="${w*.62}" fill="${C.white}"/>`).join('');
 const B={sun:`<circle cx="12" cy="12" r="4.3" ${st(C.gold)}/>`+rays(12,12,7.4,2,C.gold),
  moon:P(MO,C.violet)+`<circle cx="16.6" cy="5.8" r="${w*.55}" fill="${C.gold}"/><circle cx="20" cy="9.2" r="${w*.45}" fill="${C.gold}"/>`,
  partly:behind(`<circle cx="15.6" cy="8" r="3.3" ${st(C.gold)}/>`+rays(15.6,8,5.9,1.1,C.gold,[0,5,6,7])),
  partlynight:behind(`<g transform="translate(25 .2) scale(-.62 .62)"><path d="${MO}" ${st(C.violet,1.5)}/></g>`),
  cloud:cloud(-.8),
  rain:cloud(-3.4)+drops([8.6,12.8,17],C.sky,3.4), drizzle:cloud(-3.4)+drops([9.5,15.8],C.sky,2),
  storm:cloud(-3.4)+P('M12.9 13.6l-2.7 4h3.700l-2.500 4',C.gold), snow:cloud(-3.4)+flake([[8,18.6],[12,20.9],[16,18.6]]),
  fog:cloud(-3.4)+P('M5.500 18.600h13M8 21.600h8',C.sky)};
 return `<svg class="ic" width="${s}" height="${s}" viewBox="0 0 24 24" ${extra}>${B[n]}</svg>`}
const drop=(s,c=C.sky)=>`<svg width="${s}" height="${s}" viewBox="0 0 24 24"><path d="M12 3c3.500 4.300 6 7.300 6 10.800a6 6 0 0 1-12 0C6 10.300 8.500 7.300 12 3z" fill="${c}"/></svg>`;
const wind=s=>`<svg width="${s}" height="${s}" viewBox="0 0 24 24"><path d="M3 9h11a3 3 0 1 0-3-3M3 13.500h15.500a3 3 0 1 1-3 3M3 18h7" fill="none" stroke="${C.cream}" stroke-width="2.300" stroke-linecap="round"/></svg>`;
const hum=s=>`<svg width="${s}" height="${s}" viewBox="0 0 24 24"><path d="M12 3c3.500 4.300 6 7.300 6 10.800a6 6 0 0 1-12 0C6 10.300 8.500 7.300 12 3z" fill="none" stroke="${C.cream}" stroke-width="2.200"/><path d="M8.500 14h7" stroke="${C.cream}" stroke-width="2.200"/></svg>`;
const NAMES=['sun','moon','partly','partlynight','cloud','fog','drizzle','rain','storm','snow'];
const ascii=[...Array(95)].map((_,i)=>32+i), range=(a,b)=>[...Array(b-a+1)].map((_,i)=>a+i), latin=range(160,255),
 // the letters of the place's name: Latin with its accents, Greek, Cyrillic, dashes and apostrophes
 name=[...ascii,...latin,...range(0x100,0x17F),...range(0x218,0x21B),0x386,...range(0x388,0x38A),0x38C,...range(0x38E,0x3A1),...range(0x3A3,0x3CE),...range(0x400,0x45F),0x490,0x491,...range(0x1E80,0x1E85),0x1E9E,...range(0x1EA0,0x1EF9),0x2013,0x2018,0x2019], digits=[...'-0123456789'].map(c=>c.charCodeAt(0));
const F=[['F12',12,500,[...ascii,176]],['F14',14,500,[...ascii,176]],['F15',15,600,name],['F16',16,500,[...ascii,176]],['F17B',17,700,[...ascii,176]],['F20',20,600,[...ascii,176]],['F20B',20,700,[...digits,176]],['F34',34,600,[176]],['F50',50,600,digits],['F66',66,600,digits]];
const I=[]; for(const n of NAMES)for(const [s,w] of [[104,1.55],[84,1.6],[38,2],[34,2]])I.push([`${n}_${s}`,s,icon(n,s,w)]);
I.push(['drop_17',17,drop(17)],['drop_14',14,drop(14)],['drop_11',11,drop(11)],['wind_17',17,wind(17)],['hum_17',17,hum(17)]);
const page=`<!doctype html><meta charset=utf-8><style>${ff(500,'Inter-Medium.ttf')+ff(600,'Inter-SemiBold.ttf')+ff(700,'Inter-Bold.ttf')}</style><pre id=o>wait</pre><script>
const F=${JSON.stringify(F)},I=${JSON.stringify(I)};(async()=>{await Promise.all([500,600,700].map(w=>document.fonts.load(w+' 20px I')));const out={f:[],i:[]};
const box=(d,w,h)=>{let x0=w,y0=h,x1=-1,y1=-1;for(let y=0;y<h;y++)for(let x=0;x<w;x++)if(d[(y*w+x)*4+3]>7){x0=Math.min(x0,x);x1=Math.max(x1,x);y0=Math.min(y0,y);y1=Math.max(y1,y)}return x1<0?[0,0,0,0]:[x0,y0,x1-x0+1,y1-y0+1]};
for(const [n,px,w,cs] of F){const c=document.createElement('canvas');c.width=c.height=px*2+8;const g=c.getContext('2d',{willReadFrequently:true});g.font=w+' '+px+'px I';const gl=[];for(const u of cs){g.clearRect(0,0,c.width,c.height);g.fillStyle='#fff';const s=String.fromCharCode(u);g.fillText(s,8,px+8);const d=g.getImageData(0,0,c.width,c.height).data;const [x,y,W,H]=box(d,c.width,c.height);const a=[];for(let j=0;j<H;j++)for(let i=0;i<W;i++)a.push(d[((y+j)*c.width+x+i)*4+3]);gl.push([u,Math.round(g.measureText(s).width*16),x-8,y-px-8,W,H,a])}out.f.push([n,px,gl])}
for(const [n,s,svg] of I){const im=new Image();im.src='data:image/svg+xml,'+encodeURIComponent(svg.replace('<svg','<svg xmlns="http://www.w3.org/2000/svg"'));await im.decode();const c=document.createElement('canvas');c.width=c.height=s;const g=c.getContext('2d',{willReadFrequently:true});g.drawImage(im,0,0,s,s);const d=g.getImageData(0,0,s,s).data;const [x,y,W,H]=box(d,s,s);const a=[];for(let j=0;j<H;j++)for(let i=0;i<W;i++){const k=((y+j)*s+x+i)*4;a.push([d[k],d[k+1],d[k+2],d[k+3]])}out.i.push([n,x,y,W,H,a])}
o.textContent=JSON.stringify(out)})()</script>`;
writeFileSync(D+'/_a.html',page);
const dom=execFileSync(CH,['--headless=new','--no-sandbox','--disable-gpu','--disable-lcd-text','--virtual-time-budget=20000','--dump-dom','file://'+D+'/_a.html'],{maxBuffer:1<<28,stdio:['ignore','pipe','ignore']}).toString(); rmSync(D+'/_a.html');
const O=JSON.parse(dom.match(/<pre id="o">(.*?)<\/pre>/s)[1]);
let bits=[],h='/* Written by gen_assets.mjs: letters of Inter (SIL Open Font License 1.1) and the app\'s own icons */\n#ifndef WX_ASSETS_H\n#define WX_ASSETS_H\n#include <stdint.h>\n\n'
+'typedef struct { uint16_t code, adv; int8_t x, y; uint8_t w, h; uint32_t at; } wx_glyph_t; /* adv in 1/16 px; y from the baseline; at: half bytes */\ntypedef struct { const wx_glyph_t *g; int n; } wx_font_t;\ntypedef struct { uint8_t x, y, w, h; uint32_t at; } wx_icon_t; /* at: pixels in ICON_RGB and ICON_A */\n\n', st='';
for(const [n,,gl] of O.f){st+=`static const wx_glyph_t ${n}_G[] = {\n`;for(const [u,adv,x,y,w,hh,a] of gl){st+=`{${u},${adv},${x},${y},${w},${hh},${bits.length}},`;for(const v of a)bits.push(Math.round(v/17))}st+=`\n};\nstatic const wx_font_t ${n} = { ${n}_G, ${gl.length} };\n`}
if(bits.length&1)bits.push(0); const by=[];for(let i=0;i<bits.length;i+=2)by.push(bits[i]<<4|bits[i+1]);
const lines=a=>{let s='';for(let i=0;i<a.length;i+=24)s+=a.slice(i,i+24).join(',')+',\n';return s};
const rgb=[],al=[];let ic='';const names=[];for(const [n,x,y,w,hh,a] of O.i){names.push(n);ic+=`{${x},${y},${w},${hh},${al.length}},\n`;for(const [r,g,b,v] of a){rgb.push(v?((r>>3)<<11)|((g>>2)<<5)|(b>>3):0);al.push(v)}}
h+='static const uint8_t GLYPH_A[] = {\n'+lines(by)+'};\n'+st+'\nenum { '+names.map(n=>'IC_'+n.toUpperCase()).join(', ')+' };\nstatic const wx_icon_t ICONS[] = {\n'+ic+'};\nstatic const uint16_t ICON_RGB[] = {\n'+lines(rgb)+'};\nstatic const uint8_t ICON_A[] = {\n'+lines(al)+'};\n#endif\n';
writeFileSync(D+'/assets.h',h); console.log('glyph bytes',by.length,'icon pixels',al.length);
