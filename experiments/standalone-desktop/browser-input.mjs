// Real input against an explicitly named, disposable Webtop project only.
import {spawn,execFileSync} from 'node:child_process';
import {mkdtempSync,readFileSync,rmSync,writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';import {join} from 'node:path';
const [project,webPort]=process.argv.slice(2);if(!/^wo-[a-z0-9][a-z0-9-]*$/.test(project??'')||!/^\d{4,5}$/.test(webPort??'')||Number(webPort)===3001)throw Error('Usage: node experiments/standalone-desktop/browser-input.mjs wo-trial PORT');
const profile=mkdtempSync(join(tmpdir(),'wo-standalone-input-')),wait=ms=>new Promise(r=>setTimeout(r,ms));
const prefix='source /etc/profile.d/webtop.sh; export XDG_RUNTIME_DIR=/config/.XDG LD_LIBRARY_PATH=/opt/sw/lib; export HYPRLAND_INSTANCE_SIGNATURE=$(hyprctl instances -j | jq -er ".[0].instance") WAYLAND_DISPLAY=$(hyprctl instances -j | jq -er ".[0].wl_socket"); ';
const run=cmd=>execFileSync('docker',['compose','-p',project,'exec','-T','-u','1000','desktop','bash','-lc',prefix+cmd],{encoding:'utf8'}).trim();
const clients=()=>JSON.parse(run('hyprctl clients -j'));
let browser,ws;
try{
 run('rm -f /tmp/webtopstandaloneinput');
 browser=spawn('/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',['--headless=new','--no-first-run','--no-default-browser-check','--mute-audio',...(process.env.WEBTOP_TEST_SPKI?['--ignore-certificate-errors-spki-list='+process.env.WEBTOP_TEST_SPKI]:[]),'--autoplay-policy=no-user-gesture-required','--window-size=1728,1046','--remote-debugging-port=0','--user-data-dir='+profile,'about:blank'],{stdio:'ignore'});
 let port;for(let i=0;i<80;i++){try{port=readFileSync(join(profile,'DevToolsActivePort'),'utf8').split('\n')[0];break}catch{await wait(200)}}if(!port)throw Error('Chrome failed to start');
 const [tab]=await(await fetch('http://127.0.0.1:'+port+'/json/list')).json();ws=new WebSocket(tab.webSocketDebuggerUrl);await new Promise((r,j)=>{ws.onopen=r;ws.onerror=j});let id=0,pending=new Map();ws.onmessage=e=>{let m=JSON.parse(e.data);if(m.id){let p=pending.get(m.id);if(p){pending.delete(m.id);m.error?p.reject(m.error):p.resolve(m.result)}}};const call=(method,params={})=>new Promise((resolve,reject)=>{let n=++id;pending.set(n,{resolve,reject});ws.send(JSON.stringify({id:n,method,params}))});const evaluate=async expression=>(await call('Runtime.evaluate',{expression,returnByValue:true,awaitPromise:true})).result.value;
 await call('Emulation.setDeviceMetricsOverride',{width:1728,height:1046,deviceScaleFactor:1,mobile:false});await call('Page.navigate',{url:'https://127.0.0.1:'+webPort+'/'});
 for(let i=0;i<60;i++){if(await evaluate('!!document.querySelector("#videoStream")?.videoWidth'))break;await wait(250)}
 const v=await evaluate('(()=>{let v=document.querySelector("#videoStream");return v?{w:v.videoWidth,h:v.videoHeight}:null})()');if(v?.w!==1728||v.h!==1046)throw Error('No matching browser video');
 const key=(type,k,code,vk,modifiers=0)=>call('Input.dispatchKeyEvent',{type,key:k,code,windowsVirtualKeyCode:vk,modifiers});
 const press=async(k,code,vk,mod=0)=>{await key('rawKeyDown',k,code,vk,mod);await key('keyUp',k,code,vk,mod);await wait(55)};
 const click=async(x,y)=>{await call('Input.dispatchMouseEvent',{type:'mouseMoved',x,y});await call('Input.dispatchMouseEvent',{type:'mousePressed',button:'left',x,y,clickCount:1});await call('Input.dispatchMouseEvent',{type:'mouseReleased',button:'left',x,y,clickCount:1});};
 await click(850,505);await wait(500);
 await key('rawKeyDown','Control','ControlLeft',17,2);await press('1','Digit1',49,2);await key('keyUp','Control','ControlLeft',17);await wait(900);
 const wid=JSON.parse(run('hyprctl monitors -j'))[0].activeWorkspace.id;if(wid!==1)throw Error('Ctrl+1 was not forwarded');
 const before=new Set(clients().map(x=>x.address));await key('rawKeyDown','Alt','AltLeft',18,1);await press('Enter','Enter',13,1);await key('keyUp','Alt','AltLeft',18);await wait(1300);
 const terminal=clients().find(x=>!before.has(x.address)&&/foot/i.test(x.class)&&x.mapped);if(!terminal)throw Error('Alt+Enter did not open a native terminal');console.log('Option/Alt + Enter opened Foot');
 for(const k of 'touch /tmp/webtopstandaloneinput'){const isLetter=/[a-z]/.test(k),code=isLetter?'Key'+k.toUpperCase():k===' '?'Space':'Slash',vk=isLetter?k.toUpperCase().charCodeAt(0):k===' '?32:191;await press(k,code,vk)}await press('Enter','Enter',13);await wait(1200);run('test -f /tmp/webtopstandaloneinput');console.log('Browser typing reached the real shell');
 const frame=await call('Page.captureScreenshot',{format:'png'});writeFileSync(join(tmpdir(),project+'-input.png'),Buffer.from(frame.data,'base64'));
 await press('F10','F10',121);await wait(1500);const folio=clients().find(x=>/folio/i.test(x.class)&&x.mapped);if(!folio)throw Error('F10 did not open Folio');console.log('F10 opened native Folio');
 await key('rawKeyDown','Control','ControlLeft',17,2);await press('2','Digit2',50,2);await key('keyUp','Control','ControlLeft',17);await wait(700);if(JSON.parse(run('hyprctl monitors -j'))[0].activeWorkspace.id!==2)throw Error('Ctrl+2 failed');console.log('Workspace shortcut forwarded');
 run('rm -f /tmp/webtopstandaloneinput');console.log('PASS: real Chrome keyboard and pointer input');
}finally{ws?.close();browser?.kill();await wait(350);rmSync(profile,{recursive:true,force:true})}
