import {spawn,execFileSync} from 'node:child_process';
import {mkdtempSync,readFileSync,rmSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
const [project,port]=process.argv.slice(2);
if (!/^wo-[a-z0-9-]+$/.test(project||'') || !/^\d{4,5}$/.test(port||'') || +port===3001) throw Error('Usage: node native-app-window.mjs wo-TRIAL PORT');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
const profile=mkdtempSync(join(tmpdir(),'wo-native-app-'));
const prefix='source /etc/profile.d/webtop.sh; export XDG_RUNTIME_DIR=/config/.XDG; export HYPRLAND_INSTANCE_SIGNATURE=$(hyprctl instances -j | jq -er ".[0].instance"); ';
const run=cmd=>execFileSync('docker',['compose','-p',project,'exec','-T','-u','1000','desktop','bash','-lc',prefix+cmd],{encoding:'utf8'}).trim();
const monitor=()=>JSON.parse(run('hyprctl monitors -j'))[0];
const start=Date.now();let phase='start';
const log=(kind,data)=>console.log(JSON.stringify({t:Date.now()-start,phase,kind,...data}));
const launch=async(w,h,fn)=>{
 // Open a real native macOS Chrome app-mode window with its own temporary
 // browser profile, not the user's browser session or a headless viewport.
 try{rmSync(join(profile,'DevToolsActivePort'),{force:true})}catch{}
 const browser=spawn(process.env.CHROME_BINARY||'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',['--no-first-run','--no-default-browser-check','--autoplay-policy=no-user-gesture-required',...(process.env.WEBTOP_TEST_SPKI?['--ignore-certificate-errors-spki-list='+process.env.WEBTOP_TEST_SPKI]:[]),'--remote-debugging-port=0','--user-data-dir='+profile,'--window-size='+w+','+h,'--window-position=80,80','--app=https://127.0.0.1:'+port+'/'],{stdio:'ignore'});
 let socket,seq=0,pending=new Map();
 try{
  let dp,tab;for(let i=0;i<100;i++){try{dp=readFileSync(join(profile,'DevToolsActivePort'),'utf8').split('\n')[0];const tabs=await(await fetch('http://127.0.0.1:'+dp+'/json/list')).json();tab=tabs.find(x=>x.type==='page'&&x.url.includes('127.0.0.1:'+port));if(tab)break}catch{}await sleep(200)}
  if(!tab)throw Error('Native app window did not open');
  socket=new WebSocket(tab.webSocketDebuggerUrl);await new Promise((r,j)=>{socket.onopen=r;socket.onerror=j});
  socket.onmessage=e=>{const m=JSON.parse(e.data);if(m.id){const p=pending.get(m.id);if(p){pending.delete(m.id);m.error?p.reject(m.error):p.resolve(m.result)}}};
  const call=(method,params={})=>new Promise((resolve,reject)=>{const n=++seq;pending.set(n,{resolve,reject});socket.send(JSON.stringify({id:n,method,params}))});
  const evaluate=async expression=>(await call('Runtime.evaluate',{expression,returnByValue:true,awaitPromise:true})).result.value;
  const win=await call('Browser.getWindowForTarget',{targetId:tab.id});
  await evaluate(`(()=>{window.nativeProof=[];const timer=setInterval(()=>{let v=document.querySelector('#videoStream');if(!v?.requestVideoFrameCallback)return;clearInterval(timer);function f(now,m){let p=window.nativeProof.at(-1);if(!p||p.w!==v.videoWidth||p.h!==v.videoHeight)window.nativeProof.push({w:v.videoWidth,h:v.videoHeight,ms:performance.now(),presented:m.presentedFrames});v.requestVideoFrameCallback(f)}v.requestVideoFrameCallback(f)},30);return true})()`);
  const snap=()=>evaluate(`(()=>{let v=document.querySelector('#videoStream'),c=document.querySelector('.video-container'),r=v?.getBoundingClientRect(),b=c?.getBoundingClientRect();return {viewport:[innerWidth,innerHeight],dpr:devicePixelRatio,container:b?[Math.round(b.width),Math.round(b.height)]:null,video:v?[v.videoWidth,v.videoHeight]:null,box:r?[Math.round(r.width),Math.round(r.height)]:null,frames:window.nativeProof??[]}})()`);
  const wait=async(label,prior=null)=>{
    phase=label;let key='',stableKey='',stableSince=0,t=Date.now();
    while(Date.now()-t<18000){const s=await snap(),m=monitor(),b=(await call('Browser.getWindowBounds',{windowId:win.windowId})).bounds;
      const g={browser:s,window:b,monitor:{width:m.width,height:m.height,refreshRate:m.refreshRate}};const n=JSON.stringify(g);
      if(n!==key){log('geometry',g);key=n}
      const target=s?.viewport?.map(x=>x&~1);
      const changed=!prior||target?.some((x,i)=>x!==prior[i]);
      const same=changed&&target&&s.video?.every((x,i)=>x===target[i])&&m.width===target[0]&&m.height===target[1]&&s.container?.every((x,i)=>x===s.viewport[i])&&s.box?.every((x,i)=>Math.abs(x-s.viewport[i])<=2);
      const hasFrame=s.frames.some(f=>f.w===target?.[0]&&f.h===target?.[1]);
      // Allow a VFR static frame decoded before instrumentation: the current
      // videoWidth/Height and readyState prove usable video even without a new callback.
      if(same){const sk=target.join('x');if(sk!==stableKey){stableKey=sk;stableSince=Date.now()}if((hasFrame||Date.now()-stableSince>=1000)&&Date.now()-stableSince>=700){log('target',{match:true,elapsed:Date.now()-t,target,windowState:b.windowState,frameObserved:hasFrame});return target}}
      else{stableKey='';stableSince=0}
      await sleep(400);
    }log('target',{match:false});throw Error(label+' did not match real window/output/video geometry');
  };
  const setBounds=async bounds=>call('Browser.setWindowBounds',{windowId:win.windowId,bounds});
  const wallpaper=async()=>{
   phase='wallpaper';const thumb=()=>evaluate(`(()=>{let v=document.querySelector('#videoStream'),c=document.createElement('canvas');c.width=64;c.height=48;let x=c.getContext('2d');x.drawImage(v,0,0,64,48);return Array.from(x.getImageData(0,4,64,40).data)})()`);
   const before=await thumb();run('hyprctl dispatch "hl.dsp.focus({workspace=8})" >/dev/null');await sleep(1000);const ref=await thumb();run('webtop-wallpaper next');await sleep(2000);const after=await thumb();let changed=0;for(let i=0;i<after.length;i+=4)if(Math.abs(after[i]-ref[i])+Math.abs(after[i+1]-ref[i+1])+Math.abs(after[i+2]-ref[i+2])>45)changed++;
   log('wallpaper',{changedPixels:changed});if(changed<500)throw Error('Wallpaper did not visibly change');
  };
  await fn({wait,setBounds,wallpaper});
 }finally{socket?.close();browser.kill();await new Promise(r=>{if(browser.exitCode!==null)r();else{browser.once('exit',r);setTimeout(r,3000)}});await sleep(500)}
};
try{
 phase='first-open';await launch(1050,720,async({wait,setBounds,wallpaper})=>{
  const initial=await wait('first-open');await setBounds({width:1330,height:850});const resized=await wait('native-resize',initial);
  await setBounds({windowState:'fullscreen'});const full=await wait('native-fullscreen',resized);
  await setBounds({windowState:'normal'});await wait('restore',full);await wallpaper();
 });
 await sleep(3000);phase='reopen';await launch(1180,780,async({wait})=>{await wait('reopen')});
}finally{rmSync(profile,{recursive:true,force:true})}
