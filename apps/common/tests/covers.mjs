// node covers.mjs <Chromium>: draws the pictures of the tests, as Roon sends a cover ("fit" in 92 x 92, JPEG)
import {writeFileSync,rmSync} from 'fs'; import {execFileSync} from 'child_process'; import {dirname} from 'path'; import {fileURLToPath} from 'url';
const D=dirname(fileURLToPath(import.meta.url));
const page=`<!doctype html><pre id=o>wait</pre><script>
const draw=(w,h,noise)=>{const c=document.createElement('canvas');c.width=w;c.height=h;const g=c.getContext('2d'),l=g.createLinearGradient(0,0,w,h);
l.addColorStop(0,'#F2A541');l.addColorStop(.55,'#D0506A');l.addColorStop(1,'#3B2A78');g.fillStyle=l;g.fillRect(0,0,w,h);g.fillStyle='#F6EAD6';g.beginPath();g.arc(w*.675,h*.35,h*.1625,0,7);g.fill();
g.fillStyle='#221A4A';g.beginPath();g.moveTo(0,h*.775);g.lineTo(w*.275,h*.525);g.lineTo(w*.475,h*.6875);g.lineTo(w*.65,h*.5625);g.lineTo(w,h*.8375);g.lineTo(w,h);g.lineTo(0,h);g.fill();
if(noise){let s=1;for(let i=0;i<w*h;i++){s=s*1103515245+12345&0x7fffffff;g.fillStyle='rgba('+(s>>8&255)+','+(s>>12&255)+','+(s>>16&255)+',.45)';g.fillRect(i%w,i/w|0,1,1)}}
return c.toDataURL('image/jpeg',.9).split(',')[1]};
o.textContent=JSON.stringify({square:draw(92,92),wide:draw(92,58),busy:draw(92,92,1)})</script>`;
writeFileSync(D+'/covers.html',page);
const out=execFileSync(process.argv[2],['--headless','--no-sandbox','--disable-gpu','--dump-dom','file://'+D+'/covers.html'],{encoding:'utf8',stdio:['ignore','pipe','ignore']});
rmSync(D+'/covers.html');
for(const [k,v] of Object.entries(JSON.parse(out.match(/<pre id="o">(.*?)<\/pre>/s)[1]))){writeFileSync(D+'/cover_'+k+'.jpg',Buffer.from(v,'base64'));console.log(k,Buffer.from(v,'base64').length)}
