// Standalone Hyprland -> Selkies external Wayland capture -> actual Chrome pixels.
import {spawn,execFileSync} from 'node:child_process';
import {mkdtempSync,readFileSync,rmSync,writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join,resolve} from 'node:path';
const name='wo-headless-smoke-'+process.pid,image=process.argv[2]??'wo-render-commit:trial';
const profile=mkdtempSync(join(tmpdir(),'wo-headless-browser-'));
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
const docker=(...args)=>execFileSync('docker',args,{encoding:'utf8'}).trim();
let browser,ws,started=false;
try{
 docker('run','-d','--rm','--name',name,'-p','127.0.0.1::3000','--user','1000','--mount',`type=bind,source=${resolve('experiments/render-profile/headless-session.sh')},target=/tmp/headless-session.sh,readonly`,'--entrypoint','bash',image,'/tmp/headless-session.sh','serve');started=true;
 const bind=docker('port',name,'3000/tcp');if(!/^127\.0\.0\.1:\d+$/.test(bind))throw Error('Unexpected port binding');const url='http://'+bind+'/';let ready=false;
 for(let i=0;i<80;i++){try{if((await fetch(url)).ok){ready=true;break}}catch{}await sleep(250)}if(!ready)throw Error('External capture server did not start');
 browser=spawn('/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',['--headless=new','--no-first-run','--no-default-browser-check','--autoplay-policy=no-user-gesture-required','--window-size=1280,800','--remote-debugging-port=0','--user-data-dir='+profile,'about:blank'],{stdio:'ignore'});
 let port;for(let i=0;i<80;i++){try{port=readFileSync(join(profile,'DevToolsActivePort'),'utf8').split('\n')[0];break}catch{await sleep(200)}}if(!port)throw Error('No Chrome devtools port');
 const [tab]=await(await fetch('http://127.0.0.1:'+port+'/json/list')).json();ws=new WebSocket(tab.webSocketDebuggerUrl);await new Promise((r,j)=>{ws.onopen=r;ws.onerror=j});let id=0,pending=new Map();ws.onmessage=e=>{const m=JSON.parse(e.data);if(m.id){const p=pending.get(m.id);if(p){pending.delete(m.id);m.error?p.reject(m.error):p.resolve(m.result)}}};const call=(method,params={})=>new Promise((resolve,reject)=>{const n=++id;pending.set(n,{resolve,reject});ws.send(JSON.stringify({id:n,method,params}))});const evaluate=async expression=>(await call('Runtime.evaluate',{expression,returnByValue:true,awaitPromise:true})).result.value;
 await call('Page.navigate',{url});let sample=null;for(let i=0;i<50;i++){await sleep(300);sample=await evaluate(`(()=>{const v=document.querySelector('video');if(!v||!v.videoWidth||v.readyState<2)return null;const c=document.createElement('canvas');c.width=v.videoWidth;c.height=v.videoHeight;const x=c.getContext('2d',{willReadFrequently:true});x.drawImage(v,0,0);let a=x.getImageData(0,0,c.width,c.height).data,r=0,b=0;for(let n=0;n<a.length;n+=32){if(a[n]>160&&a[n+1]<80&&a[n+2]<80)r++;if(a[n+2]>160&&a[n+1]<80&&a[n]<80)b++}return {w:c.width,h:c.height,r,b}})()`);if(sample?.r>1000&&sample?.b>1000)break}
 console.log('Browser decoded:',sample);if(!sample||sample.r<=1000||sample.b<=1000)throw Error('No verified red/blue terminal pixels from external capture');
 const png=await call('Page.captureScreenshot',{format:'png'});const path=join(tmpdir(),name+'.png');writeFileSync(path,Buffer.from(png.data,'base64'));console.log('PASS: external capture; screenshot:',path);
}finally{ws?.close();browser?.kill();await sleep(350);rmSync(profile,{recursive:true,force:true});if(started){try{console.log(docker('logs','--tail','25',name))}catch{}try{docker('stop',name)}catch{}}}
