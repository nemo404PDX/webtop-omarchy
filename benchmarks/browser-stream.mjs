import {spawn,execFileSync} from 'node:child_process';
import {mkdtempSync,readFileSync,rmSync,writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
// Run only against an explicitly named disposable Compose project.
const [project,port,label='trial',layout='tiled',rate='20']=process.argv.slice(2);
if (!project || project === 'webtop-omarchy' || !/^wo-[a-z0-9-]+$/.test(project) || !/^\d+$/.test(port || '') || !/^[a-zA-Z0-9_-]+$/.test(label) || !['tiled','floating'].includes(layout) || !['20','40'].includes(rate)) {
 console.error('Usage: node benchmarks/browser-stream.mjs wo-TRIAL PORT [LABEL] [tiled|floating] [20|40]');
 process.exit(2);
}
const profile=mkdtempSync(join(tmpdir(),'wo-benchmark-chrome-')),sleep=ms=>new Promise(r=>setTimeout(r,ms));
const browser=spawn(process.env.CHROME_BINARY || '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',['--headless=new',...(process.env.WEBTOP_TEST_SPKI ? ['--ignore-certificate-errors-spki-list='+process.env.WEBTOP_TEST_SPKI] : []),'--no-first-run','--no-default-browser-check','--autoplay-policy=no-user-gesture-required','--window-size=1728,1046','--remote-debugging-port=0','--user-data-dir='+profile,'about:blank'],{stdio:'ignore'});
let ws;
const workload='/tmp/wo-scroll-bench-'+process.pid+'.sh';
const run=arg=>execFileSync('docker',['compose','-p',project,'exec','-T','-u','1000','desktop','bash','-lc','source /etc/profile.d/webtop.sh; export XDG_RUNTIME_DIR=/config/.XDG; export HYPRLAND_INSTANCE_SIGNATURE=$(hyprctl instances -j | jq -er ".[0].instance") WAYLAND_DISPLAY=$(hyprctl instances -j | jq -r ".[0].wl_socket"); '+arg],{encoding:'utf8'}).trim();
const profileGL=process.env.WEBTOP_GL_PROFILE==='1';
const profileScene=process.env.WEBTOP_SCENE_PROFILE==='1';
const guestClock=()=>run("python3 -c 'import time; print(time.monotonic_ns())'");
const glSummary=(from,to)=>JSON.parse(run(`python3 - ${from} ${to} <<'PYTHON'
import csv, json, sys, statistics
lo, hi=map(int,sys.argv[1:]); groups={}
with open('/tmp/webtop-gl-profile.csv') as f:
    for row in csv.DictReader(f):
        try:
            ts=int(row['start_ns']); wall=float(row['wall_us']); cpu=float(row['process_cpu_us'])
        except (TypeError, ValueError): continue
        if not lo <= ts or ts+wall*1000 > hi: continue
        key=row['event']
        if key=='readpixels': key+="_"+row['width']+"x"+row['height']
        groups.setdefault(key,[]).append((wall,cpu))
result={}
for key, rows in groups.items():
    wall=sorted(x[0] for x in rows); cpu=[x[1] for x in rows]
    result[key]={'calls':len(rows),'wall_ms_mean':round(statistics.mean(wall)/1000,3),'wall_ms_p95':round(wall[int(.95*(len(wall)-1))]/1000,3),'cpu_ms_mean':round(statistics.mean(cpu)/1000,3),'total_cpu_core_seconds':round(sum(cpu)/1e6,3)}
print(json.dumps(result))
PYTHON`));
const sceneSummary=(from,to)=>JSON.parse(run(`python3 - ${from} ${to} <<'PYTHON'
import csv, json, sys, statistics
lo, hi=map(int,sys.argv[1:]); groups={}
try:
    f=open('/tmp/webtop-scene-profile.csv')
except FileNotFoundError:
    print('{}'); sys.exit(0)
with f:
    for row in csv.DictReader(f):
        try:
            ts=int(row['start_ns']); wall=float(row['wall_us']); cpu=float(row['process_cpu_us'])
            pixels=int(row['pixels']); rects=int(row['rects']); live=int(row['live_blur']); pre=int(row['pre_blur'])
        except (TypeError, ValueError): continue
        if not lo <= ts or ts+wall*1000 > hi: continue
        key=row['event']
        groups.setdefault(key,[]).append((wall,cpu,pixels,rects,live,pre))
result={}
for key, rows in groups.items():
    wall=sorted(x[0] for x in rows); cpu=[x[1] for x in rows]
    result[key]={'calls':len(rows),'wall_ms_mean':round(statistics.mean(wall)/1000,3),'wall_ms_p95':round(wall[int(.95*(len(wall)-1))]/1000,3),'cpu_ms_mean':round(statistics.mean(cpu)/1000,3),'total_cpu_core_seconds':round(sum(cpu)/1e6,3),'damage_pixels_mean':round(statistics.mean(x[2] for x in rows)),'damage_rects_mean':round(statistics.mean(x[3] for x in rows),2),'live_blur_calls':sum(x[4] for x in rows),'pre_blur_calls':sum(x[5] for x in rows)}
print(json.dumps(result))
PYTHON`));
const snapshot=()=>JSON.parse(run(`python3 - <<'PYTHON'
import glob, json, os
stats = dict(line.split() for line in open('/sys/fs/cgroup/cpu.stat'))
procs = {}
for p in glob.glob('/proc/[0-9]*/stat'):
    try:
        s = open(p).read()
        a, b = s.index('('), s.rindex(')')
        fields = s[b+2:].split()
        procs[s[:a].strip()] = [s[a+1:b], int(fields[11])+int(fields[12]), int(fields[19])]
    except (OSError, ValueError, IndexError):
        pass
print(json.dumps({"usage":int(stats["usage_usec"]),"ticks":os.sysconf("SC_CLK_TCK"),"procs":procs}))
PYTHON`));
const processCPU=(a,b,seconds)=>{
 const totals={};
 for(const [pid,[name,ticks,start]] of Object.entries(b.procs)){
  const old=a.procs[pid];if(!old||old[2]!==start)continue;
  totals[name]=(totals[name]||0)+(ticks-old[1])*100/b.ticks/seconds;
 }
 return Object.fromEntries(Object.entries(totals).sort((a,b)=>b[1]-a[1]).slice(0,8).map(([k,v])=>[k,Math.round(v*10)/10]));
};
try {
 run(`cat > ${workload} <<'WORKLOAD'
#!/bin/sh
i=0
while [ "$i" -lt ${Number(rate)*17} ]; do
    printf '%04d  The quick brown fox jumps over the lazy dog.  0123456789  ABCDEFGHIJKLMNOPQRSTUVWXYZ\\n' "$i"
    i=$((i+1))
    sleep ${1/Number(rate)}
done
sleep 2
WORKLOAD
chmod 700 ${workload}`);
 let debugPort;for(let i=0;i<70;i++){try{debugPort=readFileSync(join(profile,'DevToolsActivePort'),'utf8').split('\n')[0];break}catch{await sleep(200)}}
 if(!debugPort)throw Error("Chrome did not open");
 const [tab]=await(await fetch('http://127.0.0.1:'+debugPort+'/json/list')).json();ws=new WebSocket(tab.webSocketDebuggerUrl);await new Promise((r,j)=>{ws.onopen=r;ws.onerror=j});
 let id=0;const pending=new Map();ws.onmessage=e=>{const m=JSON.parse(e.data);if(m.id){const p=pending.get(m.id);if(p){pending.delete(m.id);m.error?p.reject(m.error):p.resolve(m.result)}}};
 const call=(method,params={})=>new Promise((resolve,reject)=>{const n=++id;pending.set(n,{resolve,reject});ws.send(JSON.stringify({id:n,method,params}))});
 const evaluate=async expression=>(await call('Runtime.evaluate',{expression,returnByValue:true,awaitPromise:true})).result.value;
 await call('Emulation.setDeviceMetricsOverride',{width:1728,height:1046,deviceScaleFactor:1,mobile:false});await call('Page.navigate',{url:'https://127.0.0.1:'+port+'/'});await sleep(6500);
 run('hyprctl dispatch "hl.dsp.focus({workspace=9})" >/dev/null');await sleep(2500);
 const video=await evaluate('(()=>{let v=document.querySelector("#videoStream");return {width:v?.videoWidth,height:v?.videoHeight,ready:v?.readyState,visible:v?.getBoundingClientRect().width}})()');if(video.width!==1728||video.height!==1046)throw Error('Unexpected stream '+JSON.stringify(video));
 await evaluate('(()=>{let v=document.querySelector("#videoStream");window.benchFrames=[];let f=(now,m)=>{window.benchFrames.push([now,m.presentedFrames]);v.requestVideoFrameCallback(f)};v.requestVideoFrameCallback(f);return true})()');
 const sample=async(ms)=>{await evaluate('window.benchFrames=[]');let start=(profileGL||profileScene)?guestClock():null,before=snapshot(),t=performance.now();await sleep(ms);let after=snapshot(),elapsed=(performance.now()-t)/1000,stop=(profileGL||profileScene)?guestClock():null;let list=await evaluate('window.benchFrames');let gaps=list.slice(1).map((v,i)=>v[0]-list[i][0]).sort((a,b)=>a-b);return {seconds:elapsed,containerCPUPercent:(after.usage-before.usage)/elapsed/10000,processCPUPercent:processCPU(before,after,elapsed),frameCallbacks:list.length,framesPerSecond:list.length/elapsed,p95FrameGapMs:gaps.length?gaps[Math.floor((gaps.length-1)*.95)]:null,...(profileGL?{gl:glSummary(start,stop)}:{}),...(profileScene?{scene:sceneSummary(start,stop)}:{})}};
 if(profileGL)await sleep(15000);
 const idle=await sample(profileGL?20000:10000);
 // Controlled scroll: 20 lines per second with fixed payload; same Foot workload on both images.
 run(`hyprctl eval 'hl.exec_cmd("foot --title=webtop-benchmark ${workload}")' >/dev/null`);
 await sleep(700);const clients=JSON.parse(run('hyprctl clients -j'));let terminal=clients.find(c=>c.title==='webtop-benchmark');if(!terminal)throw Error('Benchmark terminal did not open');
 if(layout==='floating'){
  run(`hyprctl dispatch 'hl.dsp.window.float({action="toggle",window="address:${terminal.address}"})' >/dev/null`);
  run(`hyprctl dispatch 'hl.dsp.window.resize({x=850,y=500,relative=false,window="address:${terminal.address}"})' >/dev/null`);
 }
 await sleep(600);terminal=JSON.parse(run('hyprctl clients -j')).find(c=>c.title==='webtop-benchmark');
 if(layout==='floating' && (!terminal.floating||terminal.size[0]!==850||terminal.size[1]!==500))throw Error('Could not set floating benchmark size: '+JSON.stringify(terminal.size));
 const active=await sample(12000);
 const {data}=await call('Page.captureScreenshot',{format:'png'});writeFileSync('/tmp/wo-bench-'+label+'.png',Buffer.from(data,'base64'));
 console.log(JSON.stringify({label,layout,rate:Number(rate),windowSize:terminal.size,video,monitor:run('hyprctl monitors -j | jq -c ".[]|[.width,.height,.refreshRate]"'),idle,active},null,2));
}finally{try{run(`rm -f ${workload}`)}catch{} ws?.close();browser.kill();await sleep(400);rmSync(profile,{recursive:true,force:true});}
