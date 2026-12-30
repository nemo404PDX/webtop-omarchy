// Real CPU Vulkan -> memfd -> Wayland -> Selkies -> Chrome smoke test.
// Only a disposable loopback-bound container is created; no project volumes.
import {spawn,execFileSync} from 'node:child_process';
import {mkdtempSync, readFileSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
const image=process.argv[2] ?? 'wo-cpu-buffer-probe';
const name='wo-cpu-buffer-smoke-'+process.pid;
const profile=mkdtempSync(join(tmpdir(),'wo-cpubuffer-'));
const artifacts=mkdtempSync(join(tmpdir(),'wo-cpubuffer-results-'));
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
const docker=(...args)=>execFileSync('docker',args,{encoding:'utf8'}).trim();
let browser,ws,probe,started=false;
try {
  docker('run','-d','--rm','--name',name,'-p','127.0.0.1::3000','-e','LP_NUM_THREADS=3','--entrypoint','bash',image,'-lc',
    'set -eu; export HOME=/tmp/wo-home XDG_RUNTIME_DIR=/tmp/wo-runtime; mkdir -m700 "$HOME" "$XDG_RUNTIME_DIR"; exec dbus-run-session -- selkies --wayland --wm --public --port=3000 --wayland-socket-index=1');
  started=true;
  const bind=docker('port',name,'3000/tcp');
  if(!/^127\.0\.0\.1:\d+$/.test(bind))throw Error('Unexpected port binding: '+bind);
  const url='http://'+bind+'/';
  let ready=false;
  for(let j=0;j<30;j++){try{if((await fetch(url)).ok){ready=true;break}}catch{}await sleep(250)}
  if(!ready)throw Error('Selkies trial did not start');
  browser=spawn('/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',['--headless=new','--no-first-run','--no-default-browser-check','--disable-gpu','--autoplay-policy=no-user-gesture-required','--window-size=1280,800','--remote-debugging-port=0','--user-data-dir='+profile,'about:blank'],{stdio:'ignore'});
  let port;
  for(let i=0;i<50;i++){try{port=readFileSync(join(profile,'DevToolsActivePort'),'utf8').split('\n')[0];break}catch{await sleep(200)}}
  if(!port)throw Error('Chrome did not create a DevTools port');
  const [tab]=await (await fetch('http://127.0.0.1:'+port+'/json/list')).json();
  ws=new WebSocket(tab.webSocketDebuggerUrl);await new Promise((r,j)=>{ws.onopen=r;ws.onerror=j});
  let id=0;const pending=new Map();
  ws.onmessage=e=>{const m=JSON.parse(e.data);if(m.id){const p=pending.get(m.id);if(p){pending.delete(m.id);m.error?p.reject(m.error):p.resolve(m.result)}}};
  const call=(method,params={})=>new Promise((resolve,reject)=>{const n=++id;pending.set(n,{resolve,reject});ws.send(JSON.stringify({id:n,method,params}))});
  const evaluate=async expression=>(await call('Runtime.evaluate',{expression,returnByValue:true})).result.value;
  await call('Page.enable');await call('Page.navigate',{url});
  let stream;
  for(let j=0;j<40;j++){stream=await evaluate('(()=>{const v=document.querySelector("video");return v?{width:v.videoWidth,height:v.videoHeight,ready:v.readyState}:null})()');if(stream?.ready>=2&&stream.width)break;await sleep(300)}
  if(!stream?.width||stream.ready<2)throw Error('No browser video stream');
  console.log('Browser stream',stream);
  probe=spawn('docker',['exec','-e','HOME=/tmp/wo-home','-e','XDG_RUNTIME_DIR=/tmp/wo-runtime','-e','WAYLAND_DISPLAY=wayland-1',name,'cpu-buffer-probe','vk-host-image','640','360','180','wayland'],{stdio:['ignore','pipe','pipe']});
  let result='',status=null;
  probe.stdout.on('data',x=>{result+=x;process.stdout.write(x)});probe.stderr.on('data',x=>process.stderr.write(x));
  const done=new Promise(resolve=>probe.once('exit',x=>{status=x;resolve(x)}));
  let checker=false;
  // Look at decoded browser pixels, not just server startup or a test counter.
  for(let j=0;j<40&&status===null;j++){
    await sleep(120);
    const colors=await evaluate(`(()=>{const v=document.querySelector("video");if(!v||v.readyState<2)return null;const c=document.createElement("canvas");c.width=v.videoWidth;c.height=v.videoHeight;const g=c.getContext("2d",{willReadFrequently:true});g.drawImage(v,0,0);const a=g.getImageData(0,0,c.width,c.height).data;let red=0,blue=0;for(let n=0;n<a.length;n+=4*8){if(a[n]>175&&a[n+1]<75&&a[n+2]<75)red++;if(a[n+2]>175&&a[n+1]<75&&a[n]<75)blue++}return {red,blue}})()`);
    if(colors?.red>1000&&colors?.blue>1000){if(!checker){const png=await call('Page.captureScreenshot',{format:'png'});writeFileSync(join(artifacts,'checkerboard.png'),Buffer.from(png.data,'base64'));console.log('Decoded browser red/blue samples:',colors)}checker=true;}
  }
  status=await Promise.race([done,new Promise(resolve=>{const t=setTimeout(()=>resolve(-1),30000);t.unref()})]);
  if(status!==0||!result.includes('PASS')||!checker)throw Error('Probe did not complete and show both colors in the decoded stream');
  console.log('PASS: real browser-visible Wayland shared buffer; screenshot:',join(artifacts,'checkerboard.png'));
}finally{
  probe?.kill();ws?.close();browser?.kill();await sleep(350);
  rmSync(profile,{recursive:true,force:true});
  if(started){try{docker('stop',name)}catch{}}
}
