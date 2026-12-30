import {spawn,execFileSync} from 'node:child_process';
import {mkdtempSync, readFileSync, rmSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
// Run only against an isolated, disposable Webtop project with its own share.
const [project, webPort] = process.argv.slice(2);
if (!/^wo-[a-z0-9][a-z0-9-]*$/.test(project ?? '') || !/^\d{4,5}$/.test(webPort ?? '') || Number(webPort) === 3001) {
  throw Error('Usage: node benchmarks/browser-capture.mjs wo-fresh 3443');
}
const profile=mkdtempSync(join(tmpdir(),'wo-capture-chrome-'));
const artifacts=mkdtempSync(join(tmpdir(),'wo-capture-results-'));
console.log('Screenshots:', artifacts);
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
const browser=spawn('/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',['--headless=new','--no-first-run','--no-default-browser-check','--disable-gpu','--autoplay-policy=no-user-gesture-required','--window-size=1280,800','--remote-debugging-port=0','--user-data-dir='+profile,'about:blank'],{stdio:'ignore'});
let ws;
const shell='export XDG_RUNTIME_DIR=/config/.XDG; export HYPRLAND_INSTANCE_SIGNATURE=$(hyprctl instances -j | jq -er ".[0].instance"); export WAYLAND_DISPLAY=$(hyprctl instances -j | jq -r ".[0].wl_socket"); source /etc/profile.d/webtop.sh; ';
const query=(arg)=>JSON.parse(execFileSync('docker',['compose','-p',project,'exec','-T','-u','1000','desktop','bash','-lc',shell+arg],{encoding:'utf8'}));
const clients=()=>query('hyprctl clients -j');
const run=(arg)=>execFileSync('docker',['compose','-p',project,'exec','-T','-u','1000','desktop','bash','-lc',shell+arg],{encoding:'utf8'}).trim();
try {
  let port;
  for(let i=0;i<50;i++){try{port=readFileSync(join(profile,'DevToolsActivePort'),'utf8').split('\n')[0];break}catch{await sleep(200)}}
  if(!port)throw Error('Chrome did not create a DevTools port');
  const [tab]=await (await fetch('http://127.0.0.1:'+port+'/json/list')).json();
  ws=new WebSocket(tab.webSocketDebuggerUrl);await new Promise((r,j)=>{ws.onopen=r;ws.onerror=j});
  let id=0;const pending=new Map();
  ws.onmessage=e=>{const m=JSON.parse(e.data);if(m.id){const p=pending.get(m.id);if(p){pending.delete(m.id);m.error?p.reject(m.error):p.resolve(m.result)}}};
  const call=(method,params={})=>new Promise((resolve,reject)=>{const n=++id;pending.set(n,{resolve,reject});ws.send(JSON.stringify({id:n,method,params}))});
  const evaluate=async expression=>(await call('Runtime.evaluate',{expression,returnByValue:true})).result.value;
  const key=(type,key,code,modifiers,windowsVirtualKeyCode)=>call('Input.dispatchKeyEvent',{type,key,code,modifiers,windowsVirtualKeyCode});
  await call('Page.enable');await call('Page.navigate',{url:'https://127.0.0.1:'+webPort+'/'});await sleep(8500);
  const c=await evaluate('(()=>{let list=[...document.querySelectorAll("canvas,video,#stream")].map(x=>({r:x.getBoundingClientRect(),id:x.id,tag:x.tagName,iw:x.width,ih:x.height})).filter(x=>x.r.width>0&&x.r.height>0);list.sort((a,b)=>b.r.width*b.r.height-a.r.width*a.r.height);let v=list[0];console.log(list);return {x:v.r.x,y:v.r.y,w:v.r.width,h:v.r.height,id:v.id,tag:v.tag,iw:v.iw,ih:v.ih,platform:navigator.platform}})()');
  console.log('Canvas',c);
  const click=async(x,y)=>{await call('Input.dispatchMouseEvent',{type:'mouseMoved',x,y});await call('Input.dispatchMouseEvent',{type:'mousePressed',x,y,button:'left',clickCount:1});await call('Input.dispatchMouseEvent',{type:'mouseReleased',x,y,button:'left',clickCount:1});await sleep(900);};
  if(clients().some(w=>w.workspace.id===8)) throw Error('Workspace 8 must be empty in the isolated trial');
  run(`hyprctl dispatch 'hl.dsp.focus({workspace=8})'`);
  run("printf '%s\\n' 'printf \"WEBTOP CAPTURE 2468\\n\"' 'sleep 180' > /tmp/webtop-capture-fixture.sh");
  run(`hyprctl dispatch 'hl.dsp.exec_cmd("foot -o main.font=JetBrainsMono:size=26 --title=CaptureTest bash /tmp/webtop-capture-fixture.sh")'`);
  await sleep(1300);
  await click(c.x+c.w/2,c.y+c.h/2);
  const fixture=clients().find(w=>w.title==='CaptureTest'&&w.workspace.id===8);
  if(!fixture)throw Error('Synthetic terminal did not open');
  const existing=run('find ~/Pictures/Screenshots -name "screenshot-*.png" 2>/dev/null | wc -l');

  const mouse=async(type,x,y,button='none',buttons=0)=>call('Input.dispatchMouseEvent',{type,x,y,button,buttons,clickCount:1});
  const shot=async name=>{const png=await call('Page.captureScreenshot',{format:'png'}); (await import('node:fs')).writeFileSync(join(artifacts,name+'.png'),Buffer.from(png.data,'base64'));};
  const press=async(k,code,vk,ctrl=false,shift=false)=>{if(ctrl)await key('rawKeyDown','Control','ControlLeft',2,17);if(shift)await key('rawKeyDown','Shift','ShiftLeft',(ctrl?2:0)|8,16);const m=(ctrl?2:0)|(shift?8:0);await key('rawKeyDown',k,code,m,vk);await key('keyUp',k,code,m,vk);if(shift)await key('keyUp','Shift','ShiftLeft',ctrl?2:0,16);if(ctrl)await key('keyUp','Control','ControlLeft',0,17);await sleep(700)};
  await shot('fixture');
  await press('F8','F8',119,true);
  console.log('OCR picker',run('pgrep -x slurp'));
  await shot('ocr-picker');
  let x=c.x+c.w*.008,y=c.y+c.h*.055,xx=c.x+c.w*.66,yy=c.y+c.h*.18;
  await mouse('mouseMoved',x,y);
  await mouse('mousePressed',x,y,'left',1);
  await mouse('mouseMoved',xx,yy,'left',1);
  await mouse('mouseReleased',xx,yy,'left',0);
  await sleep(1800);
  const ocr=run('timeout 3 wl-paste -n');console.log('OCR:',ocr);
  if(!ocr.includes('WEBTOP CAPTURE 2468'))throw Error('Expected recognized synthetic text');
  await press('F9','F9',120,true);
  console.log('Color picker',run('pgrep -x hyprpicker'));
  await click(c.x+c.w*.8,c.y+c.h*.6);
  await sleep(1300);
  const color=run('timeout 3 wl-paste -n');console.log('Color:',color);
  if(!/^#[0-9A-Fa-f]{6}$/.test(color))throw Error('Color picker clipboard invalid');
  await press('F8','F8',119);
  console.log('Omasnap overlay',run('pgrep -x omasnap'));
  await shot('region-picker');
  await mouse('mouseMoved',x,y);await mouse('mousePressed',x,y,'left',1);await mouse('mouseMoved',xx,yy,'left',1);await mouse('mouseReleased',xx,yy,'left',0);await sleep(1500);
  await shot('region-selected');
  const after=run('find ~/Pictures/Screenshots -name "screenshot-*.png" | wc -l');
  if(Number(after)<=Number(existing)) throw Error('Native region capture did not save a new PNG');
  console.log('Native screenshot files',run('ls -t ~/Pictures/Screenshots | head -4'));
  run(`hyprctl dispatch 'hl.dsp.window.close({window="address:${fixture.address}"})'`);
  console.log('Browser OCR and color picker checks passed');
}finally{ws?.close();browser.kill();await sleep(350);rmSync(profile,{recursive:true,force:true});}
