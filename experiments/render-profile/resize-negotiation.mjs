import {spawn,execFileSync} from 'node:child_process';
import {mkdtempSync,readFileSync,rmSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
// Exercise only an explicitly named isolated trial with synthetic desktop.
const [project,port]=process.argv.slice(2);
if (!/^wo-[a-z0-9-]+$/.test(project||'') || !/^\d{4,5}$/.test(port||'') || +port===3001) throw Error('Usage: node resize-negotiation.mjs wo-TRIAL PORT');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
const profile=mkdtempSync(join(tmpdir(),'wo-resize-negotiation-'));
const prefix='source /etc/profile.d/webtop.sh; export XDG_RUNTIME_DIR=/config/.XDG; export HYPRLAND_INSTANCE_SIGNATURE=$(hyprctl instances -j | jq -er ".[0].instance"); ';
const run=cmd=>execFileSync('docker',['compose','-p',project,'exec','-T','-u','1000','desktop','bash','-lc',prefix+cmd],{encoding:'utf8'}).trim();
const monitor=()=>JSON.parse(run('hyprctl monitors -j')).map(({width,height,refreshRate,activeWorkspace})=>({width,height,refreshRate,workspace:activeWorkspace.id}))[0];
const start=Date.now();
let phase='start', failures=0;
const log=(kind,data)=>console.log(JSON.stringify({t:Date.now()-start,phase,kind,...data}));
const launch=async(width,height,fn)=>{
 const browser=spawn(process.env.CHROME_BINARY||'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',['--headless=new','--no-first-run','--no-default-browser-check','--autoplay-policy=no-user-gesture-required',...(process.env.WEBTOP_TEST_SPKI?['--ignore-certificate-errors-spki-list='+process.env.WEBTOP_TEST_SPKI]:[]),'--remote-debugging-port=0','--user-data-dir='+profile,'about:blank'],{stdio:'ignore'});
 let ws,seq=0,pending=new Map();
 try {
  let debugPort;for(let i=0;i<100;i++){try{debugPort=readFileSync(join(profile,'DevToolsActivePort'),'utf8').split('\n')[0];if((await fetch('http://127.0.0.1:'+debugPort+'/json/list')).ok)break}catch{} await sleep(200)}
  if(!debugPort)throw Error('Chrome did not open');
  const [tab]=await(await fetch('http://127.0.0.1:'+debugPort+'/json/list')).json();ws=new WebSocket(tab.webSocketDebuggerUrl);await new Promise((r,j)=>{ws.onopen=r;ws.onerror=j});
  ws.onmessage=e=>{const m=JSON.parse(e.data);if(m.id){let p=pending.get(m.id);if(p){pending.delete(m.id);m.error?p.reject(m.error):p.resolve(m.result)}return}
    if(m.method==='Runtime.consoleAPICalled'){
      const msg=m.params.args.map(a=>a.value??'').join(' ');
      if(/Sending resolution to server|Cannot send resolution|handleResizeUI:|Auto-resize|Setting manual resolution|setManualResolution ignored|Resetting resolution|Resized to window resolution|MODE websockets|dynamic resizing is disabled/i.test(msg))
         log('console',{message:msg.slice(0,350)});
    }
    if(m.method==='Network.webSocketFrameSent' && m.params.response.opcode===1){
      const t=m.params.response.payloadData;
      if(/^r,\d+x\d+(?:,\w+)?$/.test(t))log('ws-resolution',{message:t});
      if(t.startsWith('SETTINGS ')){try{const o=JSON.parse(t.slice(9));log('ws-settings',{width:o.initialClientWidth,height:o.initialClientHeight,manual:o.manual_resolution,display:o.displayId,density:o.displayScale})}catch{}}
    }
  };
  const call=(method,params={})=>new Promise((resolve,reject)=>{const n=++seq;pending.set(n,{resolve,reject});ws.send(JSON.stringify({id:n,method,params}))});
  const evaluate=async expression=>(await call('Runtime.evaluate',{expression,returnByValue:true,awaitPromise:true})).result.value;
  await call('Runtime.enable');await call('Network.enable');await call('Page.enable');
  await call('Page.addScriptToEvaluateOnNewDocument',{source:`(()=>{window.resizeProofFrames=[];let tracked=null;setInterval(()=>{let v=document.querySelector('#videoStream');if(v&&v!==tracked&&v.requestVideoFrameCallback){tracked=v;let f=(now,m)=>{if(tracked!==v)return;const s=[v.videoWidth,v.videoHeight];const prev=window.resizeProofFrames.at(-1);if(!prev||prev.width!==s[0]||prev.height!==s[1])window.resizeProofFrames.push({ms:performance.now(),width:s[0],height:s[1],presented:m.presentedFrames});v.requestVideoFrameCallback(f)};v.requestVideoFrameCallback(f)}},50)})();`});
  const resize=(w,h)=>call('Emulation.setDeviceMetricsOverride',{width:w,height:h,deviceScaleFactor:1,mobile:false});
  const snap=()=>evaluate(`(()=>{const v=document.querySelector('#videoStream'),c=document.querySelector('.video-container'),b=c?.getBoundingClientRect(),r=v?.getBoundingClientRect();return {viewport:[innerWidth,innerHeight],visual:[visualViewport?.width,visualViewport?.height],dpr:devicePixelRatio,container:b?[Math.round(b.width),Math.round(b.height)]:null,video:v?[v.videoWidth,v.videoHeight]:null,videoBox:r?[Math.round(r.width),Math.round(r.height)]:null,manual:window.manual_resolution??window.manualResolution??null,resize:window.enable_resize??null,frames:window.resizeProofFrames??[]}})()`);
  const waitTarget=async(label,w,h,limit=12000)=>{
    phase=label;const t=Date.now();let last='',s,g;
    while(Date.now()-t<limit){s=await snap();g=monitor();const key=JSON.stringify({s,g});if(key!==last){log('geometry',{browser:s,monitor:g});last=key}
      if(s?.viewport?.[0]===w&&s?.viewport?.[1]===h&&s?.video?.[0]===w&&s?.video?.[1]===h&&g.width===w&&g.height===h&&s.frames.some(f=>f.width===w&&f.height===h)){log('target',{width:w,height:h,match:true,elapsed:Date.now()-t});return true}
      await sleep(400)
    } log('target',{width:w,height:h,match:false,elapsed:Date.now()-t,browser:s,monitor:g});failures++;return false;
  };
  await resize(width,height);await call('Page.navigate',{url:'https://127.0.0.1:'+port+'/'});
  await fn({resize,evaluate,waitTarget});
 }finally{ws?.close();browser.kill();await new Promise(r=>{if(browser.exitCode!==null)r();else{browser.once('exit',r);setTimeout(r,2000)}});await sleep(300)}
};
try{
 phase='first-open';await launch(1280,800,async({waitTarget})=>{await waitTarget('first-open',1280,800)});
 await sleep(4000);
 for(let i=0;i<Number(process.env.WEBTOP_SAME_SIZE_REPEATS||1);i++){
  if(i>0)await sleep(Number(process.env.WEBTOP_SAME_SIZE_IDLE_MS||10000));
  phase='same-size-reopen-'+(i+1);await launch(1280,800,async({waitTarget})=>{await waitTarget('same-size-reopen-'+(i+1),1280,800)});
 }
 await sleep(4000);
 phase='reopen';await launch(1728,1084,async({resize,evaluate,waitTarget})=>{
  await waitTarget('reopen',1728,1084);
  phase='live-resize';await resize(1728,1046);
  const auto=await waitTarget('live-resize',1728,1046);
  if(!auto){phase='manual-fallback';await evaluate(`window.postMessage({type:'setManualResolution',width:1728,height:1046},window.location.origin)`);await waitTarget('manual-fallback',1728,1046);phase='restore-auto';await evaluate(`window.postMessage({type:'resetResolutionToWindow'},window.location.origin)`);await sleep(1000)}
  phase='rapid-resize';for(const [w,h] of [[1700,1020],[1680,1028],[1670,1046]]){await resize(w,h);await sleep(100)}
  await waitTarget('rapid-resize',1670,1046);
 });
}finally{rmSync(profile,{recursive:true,force:true});if(failures)process.exitCode=1;}
