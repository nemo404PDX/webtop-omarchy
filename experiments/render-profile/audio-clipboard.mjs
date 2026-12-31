import {spawn,execFileSync} from 'node:child_process';
import {mkdtempSync,readFileSync,rmSync,writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
// Only run against a disposable, explicitly named proof stack, never the live or preview desktop.
const [project, port] = process.argv.slice(2);
if (!/^wo-audio-clip(?:-[a-z0-9]+)?$/.test(project||'') || !/^\d{4,5}$/.test(port||'') || +port<3544 || !process.env.WEBTOP_TEST_SPKI) throw Error('Usage: WEBTOP_TEST_SPKI=... node audio-clipboard.mjs wo-audio-clip PORT (disposable stack, port >=3544)');
const desktop=project+'-desktop-1';
const gateway=JSON.parse(execFileSync('docker',['inspect',project+'-caddy-1'],{encoding:'utf8'}))[0];
if(gateway.Config.Labels['com.docker.compose.project']!==project||!gateway.NetworkSettings.Ports['443/tcp']?.some(p=>p.HostIp==='127.0.0.1'&&p.HostPort===port)) throw Error('Wrong test gateway');
const container=JSON.parse(execFileSync('docker',['inspect',desktop],{encoding:'utf8'}))[0];
if(container.Config.Labels['com.docker.compose.project']!==project || !container.Mounts.some(m=>m.Name===project+'_home'&&m.Destination==='/config')) throw Error('Wrong test desktop/home');
const nonce=Date.now().toString(36)+Math.random().toString(36).slice(2,10);
const outbound='wo-browser-to-linux-'+nonce, inbound='wo-linux-to-browser-'+nonce;
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
const profile=mkdtempSync(join(tmpdir(),'wo-audio-clip-'));
const prefix='export XDG_RUNTIME_DIR=/config/.XDG PULSE_SERVER=unix:/config/.XDG/pulse/native; export WAYLAND_DISPLAY=$(hyprctl instances -j | jq -er ".[0].wl_socket"); ';
const run=cmd=>execFileSync('docker',['exec','-u','1000',desktop,'bash','-lc',prefix+cmd],{encoding:'utf8'}).trim();
const browser=spawn(process.env.CHROME_BINARY||'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',['--headless=new','--mute-audio','--no-first-run','--no-default-browser-check','--autoplay-policy=no-user-gesture-required','--ignore-certificate-errors-spki-list='+process.env.WEBTOP_TEST_SPKI,'--remote-debugging-port=0','--user-data-dir='+profile,'about:blank'],{stdio:'ignore'});
let ws,seq=0,pending=new Map();
try {
 let debugPort; for(let i=0;i<100;i++){try{debugPort=readFileSync(join(profile,'DevToolsActivePort'),'utf8').split('\n')[0];if((await fetch('http://127.0.0.1:'+debugPort+'/json/list')).ok)break}catch{}await sleep(200)}
 const [tab]=await(await fetch('http://127.0.0.1:'+debugPort+'/json/list')).json();ws=new WebSocket(tab.webSocketDebuggerUrl);await new Promise((r,j)=>{ws.onopen=r;ws.onerror=j});
 ws.onmessage=e=>{const m=JSON.parse(e.data);if(m.id){const p=pending.get(m.id); if(p){pending.delete(m.id);m.error?p.reject(m.error):p.resolve(m.result)}return}if(m.method==='Runtime.consoleAPICalled'){const msg=m.params.args.map(a=>a.value??a.description??'').join(' ');if(/clipboard|audio(context|worklet|decoder| pipeline)|playback audio|video decoder|resolution|video frame|keyframe|video pipeline|Stream started|MediaStreamTrackGenerator|2D canvas|video sink|offscreen|decoder/i.test(msg))console.log('browser:',msg.slice(0,300))}};
 const call=(method,params={})=>new Promise((resolve,reject)=>{const n=++seq;pending.set(n,{resolve,reject});ws.send(JSON.stringify({id:n,method,params}))});
 const evaluate=async expression=>{const r=await call('Runtime.evaluate',{expression,returnByValue:true,awaitPromise:true});if(r.exceptionDetails) throw new Error(JSON.stringify(r.exceptionDetails));return r.result.value};
 await call('Runtime.enable');await call('Page.enable');
 await call('Page.addScriptToEvaluateOnNewDocument',{source:`(()=>{
 let text='';window.proofClipboard={writes:[],messages:[]};window.proofDroppedVideo=0;
 if(${process.env.WEBTOP_DROP_FIRST_VIDEO==='1'}) {
  const decode=VideoDecoder.prototype.decode;let until=0;
  VideoDecoder.prototype.decode=function(chunk){if(!until)until=performance.now()+500;if(performance.now()<until){window.proofDroppedVideo++;return;}return decode.call(this,chunk)};
 }
 // An in-memory clipboard replaces the OS API to avoid touching the user's clipboard.
 const shim={readText:async()=>text,writeText:async x=>{text=x;window.proofClipboard.writes.push(x)},read:async()=>text?[new ClipboardItem({'text/plain':new Blob([text],{type:'text/plain'})})]:[],write:async items=>{for(const item of items)if(item.types.includes('text/plain')){text=await (await item.getType('text/plain')).text();window.proofClipboard.writes.push(text)}}};
 Object.defineProperty(navigator,'clipboard',{get:()=>shim});
 const original=AudioNode.prototype.connect;window.proofAnalyser=null;
 AudioNode.prototype.connect=function(dest,...args){if(dest instanceof AudioDestinationNode&&this instanceof GainNode){const a=this.context.createAnalyser();a.fftSize=4096;original.call(this,a);window.proofAnalyser=a;}return original.call(this,dest,...args)};
 window.addEventListener('message',e=>{if(e.data?.type==='clipboardContentUpdate'||e.data?.type==='pipelineStatusUpdate')window.proofClipboard.messages.push(e.data)});
 })();`});
 await call('Emulation.setDeviceMetricsOverride',{width:1280,height:800,deviceScaleFactor:1,mobile:false});
 await call('Page.navigate',{url:'https://127.0.0.1:'+port+'/'});
 for(let i=0;i<30;i++){await sleep(200);if(await evaluate('!!window.proofAnalyser && !!document.querySelector(\"#videoStream\")?.videoWidth'))break}
 const ready=await evaluate('({video:document.querySelector("#videoStream")?.videoWidth, audioLevel:window.currentAudioLevel,analyser:!!window.proofAnalyser,secure:isSecureContext})');
 console.log('ready',ready,'droppedVideo',await evaluate('window.proofDroppedVideo'));
 console.log('sinks',await evaluate(`Array.from(document.querySelectorAll('#videoCanvas,#videoStream,#videoWorkerCanvas')).map(e=>({id:e.id,display:getComputedStyle(e).display,visible:e.getBoundingClientRect().width>0,width:e.width,height:e.height,videoWidth:e.videoWidth,videoHeight:e.videoHeight,ready:e.readyState}))`));
 if(process.env.WEBTOP_PROOF_SCREENSHOT){const shot=await call('Page.captureScreenshot',{format:'png'});writeFileSync(process.env.WEBTOP_PROOF_SCREENSHOT,Buffer.from(shot.data,'base64'));}

 await evaluate(`window.postMessage({type:'clipboardUpdateFromUI',text:'${outbound}'},location.origin)`);
 let fromBrowser='';for(let i=0;i<20;i++){await sleep(300);try{fromBrowser=run('timeout 1 wl-paste -n 2>/dev/null || true')}catch{}if(fromBrowser===outbound)break}
 console.log('browser-to-linux',fromBrowser===outbound);
 run(`printf '%s' '${inbound}' | wl-copy`);
 let clip;for(let i=0;i<30;i++){await sleep(300);clip=await evaluate('window.proofClipboard');if(clip.writes.includes(inbound))break}
 console.log('linux-to-browser',JSON.stringify(clip));
 run("ffmpeg -hide_banner -loglevel error -y -f lavfi -i 'sine=frequency=997:duration=5' -ac 2 -ar 48000 /tmp/wo-proof-tone.wav && (paplay /tmp/wo-proof-tone.wav >/tmp/wo-proof-audio.log 2>&1 &)");
 const levels=[];for(let i=0;i<30;i++){await sleep(200);levels.push(await evaluate(`(()=>{const a=window.proofAnalyser;if(!a)return {analyser:false,level:window.currentAudioLevel};const d=new Float32Array(a.frequencyBinCount);a.getFloatFrequencyData(d);let j=0;for(let i=1;i<d.length;i++)if(d[i]>d[j])j=i;return{hz:Math.round(j*a.context.sampleRate/a.fftSize),db:Number.isFinite(d[j])?Math.round(d[j]):-200,level:window.currentAudioLevel,state:a.context.state}})()`))}
 console.log('audio',JSON.stringify(levels));const result={videoReady:ready.video===1280,firstFrameLossExercised:process.env.WEBTOP_DROP_FIRST_VIDEO!=='1'||(await evaluate('window.proofDroppedVideo'))>0,browserToLinux:fromBrowser===outbound,linuxToBrowser:clip?.writes.includes(inbound),audio997:levels.filter(x=>Math.abs(x.hz-997)<15&&x.db>-65).length>=5};console.log('RESULT',JSON.stringify(result));if(!Object.values(result).every(Boolean)) process.exitCode=1;
}finally{ws?.close();browser.kill();await sleep(1000);rmSync(profile,{recursive:true,force:true})}
