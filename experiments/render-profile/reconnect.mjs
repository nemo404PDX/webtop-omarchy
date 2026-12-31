import {spawn,execFileSync} from 'node:child_process';
import {mkdtempSync,readFileSync,rmSync,writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
const [project,webPort]=process.argv.slice(2);
if(!/^wo-[a-z0-9][a-z0-9-]*$/.test(project??'')||!/^\d{4,5}$/.test(webPort??'')||Number(webPort)===3001)throw Error('Usage: node experiments/render-profile/reconnect.mjs wo-trial PORT');
const pause=ms=>new Promise(r=>setTimeout(r,ms));
const prefix='source /etc/profile.d/webtop.sh; export XDG_RUNTIME_DIR=/config/.XDG LD_LIBRARY_PATH=/opt/sw/lib DBUS_SESSION_BUS_ADDRESS=unix:path=/config/.XDG/bus;  export HYPRLAND_INSTANCE_SIGNATURE=$(hyprctl instances -j | jq -er ".[0].instance"); ';
const run=(cmd)=>execFileSync('docker',['compose','-p',project,'exec','-T','-u','1000','desktop','bash','-lc',prefix+cmd],{encoding:'utf8'}).trim();
const geometry=()=>({monitor:JSON.parse(run('hyprctl monitors -j'))[0],layers:JSON.parse(run('hyprctl layers -j'))});
const sample=async(call,evaluate,label)=>{
 const frames=await evaluate(`(async()=>{let v=document.querySelector('#videoStream'); if(!v||!v.videoWidth) return {error:'no video'};let c=document.createElement('canvas'); c.width=192;c.height=108;let x=c.getContext('2d',{willReadFrequently:true}),prev,changes=[],max=0,count=0;let end=performance.now()+5000;return await new Promise(resolve=>{function capture(){x.drawImage(v,0,0,192,108);let p=x.getImageData(0,0,192,108).data,n=0; if(prev){for(let i=0;i<p.length;i+=4){if(Math.abs(p[i]-prev[i])+Math.abs(p[i+1]-prev[i+1])+Math.abs(p[i+2]-prev[i+2])>45)n++}changes.push(n);max=Math.max(max,n)}prev=p;count++;if(performance.now()<end)v.requestVideoFrameCallback(capture);else resolve({width:v.videoWidth,height:v.videoHeight,count,max,major:changes.filter(n=>n>300).length})}v.requestVideoFrameCallback(capture);setTimeout(()=>resolve({width:v.videoWidth,height:v.videoHeight,count,max,major:changes.filter(n=>n>300).length}),6000)})})()`);
 const {data}=await call('Page.captureScreenshot',{format:'png'});writeFileSync('/tmp/'+project+'-reconnect-'+label+'.png',Buffer.from(data,'base64'));
 let g=geometry();console.log(JSON.stringify({label,frames,monitor:{width:g.monitor.width,height:g.monitor.height,workspace:g.monitor.activeWorkspace},layers:Object.fromEntries(Object.entries(g.layers).map(([name,layer])=>[name,Object.values(layer.levels).flat().map(({namespace,w,h,x,y})=>({namespace,w,h,x,y}))]))}));
};
async function open(width,height,fn){
 const profile=mkdtempSync(join(tmpdir(),'wo-reconnect-commit-'));const browser=spawn('/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',['--headless=new','--no-first-run','--no-default-browser-check','--autoplay-policy=no-user-gesture-required',...(process.env.WEBTOP_TEST_SPKI?['--ignore-certificate-errors-spki-list='+process.env.WEBTOP_TEST_SPKI]:[]),'--remote-debugging-port=0','--user-data-dir='+profile,'about:blank'],{stdio:'ignore'});let ws;
 try{let port;for(let i=0;i<100;i++){try{port=readFileSync(join(profile,'DevToolsActivePort'),'utf8').split('\n')[0];break}catch{await pause(200)}}if(!port)throw Error('No devtools port');const [tab]=await(await fetch('http://127.0.0.1:'+port+'/json/list')).json();ws=new WebSocket(tab.webSocketDebuggerUrl);await new Promise((r,j)=>{ws.onopen=r;ws.onerror=j});let id=0,pending=new Map();ws.onmessage=e=>{let m=JSON.parse(e.data);if(m.id){let p=pending.get(m.id);if(p){pending.delete(m.id);m.error?p.reject(m.error):p.resolve(m.result)}}};const call=(method,params={})=>new Promise((resolve,reject)=>{let n=++id;pending.set(n,{resolve,reject});ws.send(JSON.stringify({id:n,method,params}))});const evaluate=async expression=>(await call('Runtime.evaluate',{expression,returnByValue:true,awaitPromise:true})).result.value;
 const resize=(w,h)=>call('Emulation.setDeviceMetricsOverride',{width:w,height:h,deviceScaleFactor:1,mobile:false});await resize(width,height);await call('Page.navigate',{url:'https://127.0.0.1:'+webPort+'/'});for(let i=0;i<80;i++){ if(await evaluate('!!document.querySelector(\"#videoStream\")?.videoWidth'))break;await pause(250)};await pause(1600);await fn(call,evaluate,resize);
 }finally{ws?.close();browser.kill();await pause(500);rmSync(profile,{recursive:true,force:true})}
}
const clients=JSON.parse(run('hyprctl clients -j'));
const empty=[8,9,7,6,5,4,3,2,1].find(n=>!clients.some(c=>c.workspace.id===n));if(!empty)throw Error('An empty disposable workspace is required');
run(`hyprctl dispatch 'hl.dsp.focus({workspace=${empty}})'`);
if(process.env.WEBTOP_WALLPAPER_ONLY!=='1'){await open(1280,800,async(c,e)=>{await sample(c,e,'first-open')});await pause(4000);}
const testWidth=process.env.WEBTOP_WALLPAPER_ONLY==='1'?Number(process.env.WEBTOP_TEST_WIDTH||1728):1728;
await open(testWidth,process.env.WEBTOP_WALLPAPER_ONLY==='1'?Number(process.env.WEBTOP_TEST_HEIGHT||1046):1084,async(c,e,resize)=>{await sample(c,e,'reopen');if(process.env.WEBTOP_WALLPAPER_ONLY!=='1'){await resize(1728,1046);await pause(2300);await sample(c,e,'resize');}
 if(process.env.WEBTOP_TEST_WALLPAPER==='1'){
  const pixelThumb=()=>e(`(()=>{const v=document.querySelector('#videoStream'),c=document.createElement('canvas');c.width=64;c.height=48;const x=c.getContext('2d');x.drawImage(v,0,0,64,48);return Array.from(x.getImageData(0,4,64,40).data)})()`);
  const before=await pixelThumb(),oldPath=run('readlink ~/.local/state/omarchy/current/background');run('webtop-wallpaper next');const newPath=run('readlink ~/.local/state/omarchy/current/background');if(oldPath===newPath)throw Error('Trial needs multiple wallpapers in the selected theme');
  await pause(2000);const after=await pixelThumb();let changed=0;for(let i=0;i<after.length;i+=4)if(Math.abs(after[i]-before[i])+Math.abs(after[i+1]-before[i+1])+Math.abs(after[i+2]-before[i+2])>45)changed++;
  console.log(JSON.stringify({label:'wallpaper-change',changedPixels:changed}));if(changed<500)throw Error('Wallpaper selection did not visibly reach the decoded desktop');await sample(c,e,'wallpaper-settled');
 }
 run(`hyprctl dispatch 'hl.dsp.focus({workspace=2})'`);await pause(1000);await sample(c,e,'after-switch')});
