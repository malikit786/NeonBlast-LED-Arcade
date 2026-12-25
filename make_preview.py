import os

ROOT = os.path.dirname(os.path.abspath(__file__))
HDR = os.path.join(ROOT, "esp32_c3_led_snake_rope", "WebPortal.h")

with open(HDR, "r", encoding="utf-8") as fp:
    raw = fp.read()

start_tag = 'R"rawliteral('
end_tag = ')rawliteral"'
html = raw.split(start_tag, 1)[1].rsplit(end_tag, 1)[0].strip()

mock_js = """<script>
// --- Simulated ESP32-C3 Firmware Backend for Browser Preview ---
(function(){
  let simState = 'IDLE';
  let simWave = 1, simScore = 0, simBest = 0;
  let simSnake = [], simHead = 40, simShots = [];
  let flashRgb = null, flashUntil = 0, testUntil = 0;
  let simCfg = {
    numColors: 3, btnActiveLow: 1, ledPin: 4, ledCount: 60, colorOrder: 0,
    reverseStrip: 0, brightness: 150, buzzerPin: 5, endlessMode: 0,
    startLen: 12, stepMs: 240, missPenalty: 1, powerUps: 1,
    wifiSsid: '', hostname: 'neonblast',
    colors: [
      {name:'Blue',   hex:'#0066ff', pin:0},
      {name:'Green',  hex:'#00e64d', pin:1},
      {name:'Red',    hex:'#ff1a3c', pin:3},
      {name:'Yellow', hex:'#ffcc00', pin:6},
      {name:'White',  hex:'#ffffff', pin:7}
    ]
  };
  let simBtns = [0,0,0,0,0];

  function spawnSimWave(w){
    simWave = w;
    const len = simCfg.endlessMode ? 16 : (simCfg.startLen + (w-1)*3);
    simSnake = [];
    for(let i=0;i<len;i++) simSnake.push(Math.floor(Math.random()*simCfg.numColors));
    simHead = 38;
    simShots = [];
    simState = 'PLAYING';
  }

  function resolveSimShot(c){
    if(simState !== 'PLAYING' || simSnake.length === 0) return;
    if(simSnake[0] === c){
      simSnake.shift();
      simHead = Math.min(45, simHead + 1);
      simScore += 10;
      if(simScore > simBest) simBest = simScore;
      if(simSnake.length === 0){
        simShots = [];
        if(simCfg.endlessMode) spawnSimWave(1);
        else spawnSimWave(simWave + 1);
      }
    } else if(simCfg.missPenalty >= 1){
      simSnake.unshift(c);
      simHead -= (simCfg.missPenalty === 2) ? 2 : 1;
      if(simHead <= 1){
        simShots = [];
        simState = 'GAME OVER';
        setTimeout(()=>{ if(simState==='GAME OVER') simState='IDLE'; }, 2200);
      }
    }
  }

  setInterval(()=>{
    if(simState === 'PLAYING'){
      for(let s=0; s<simShots.length; ){
        simShots[s].pos++;
        if(simShots[s].pos >= simHead - 1){
          const col = simShots[s].c;
          simShots.splice(s, 1);
          resolveSimShot(col);
          if(simState !== 'PLAYING') break;
        } else s++;
      }
    }
  }, 30);

  setInterval(()=>{
    if(simState === 'PLAYING'){
      simHead--;
      if(simHead <= 1){
        simState = 'GAME OVER';
        setTimeout(()=>{ if(simState==='GAME OVER') simState='IDLE'; }, 2200);
      }
    } else if(simState === 'LED TEST' && Date.now() > testUntil){
      simState = 'IDLE';
    }
  }, 240);

  function buildSimStrip(){
    const N = Math.min(simCfg.ledCount, 48);
    const arr = new Array(N).fill('#181e2e');
    const now = Date.now();
    if(now < flashUntil && flashRgb){
      arr.fill(flashRgb);
    } else if(simState === 'LED TEST'){
      for(let i=0;i<N;i++) arr[i] = 'hsl(' + ((i*14 + Math.floor(now/15))%360) + ', 95%, 55%)';
    } else if(simState === 'IDLE'){
      arr[0] = '#44ccff'; arr[1] = '#ffd166';
      const cHead = (N-1) - (Math.floor(now/90) % (N-4));
      for(let k=0;k<simCfg.numColors*2;k++){
        const p = cHead + k;
        if(p>=2 && p<N) arr[p] = simCfg.colors[(k>>1)%simCfg.numColors].hex;
      }
    } else if(simState === 'PLAYING'){
      const danger = simHead <= 9;
      arr[0] = danger ? ((Math.floor(now/120)%2)?'#ff0022':'#440008') : '#55ddff';
      arr[1] = danger ? '#ff3300' : '#ffd166';
      for(let i=0;i<simSnake.length;i++){
        const p = simHead + i;
        if(p>=2 && p<N){
          const cHex = simCfg.colors[simSnake[i]%simCfg.numColors].hex;
          arr[p] = (i===0 && Math.floor(now/120)%4===0) ? '#252d44' : cHex;
        }
      }
      for(let s=0;s<simShots.length;s++){
        const p = simShots[s].pos;
        if(p>=0 && p<N) arr[p] = simCfg.colors[simShots[s].c%simCfg.numColors].hex;
      }
    } else if(simState === 'GAME OVER'){
      for(let i=0;i<N;i++) arr[i] = (Math.floor(now/120)%2) ? '#ff0022' : '#3a0008';
    }
    return simCfg.reverseStrip ? arr.reverse() : arr;
  }

  const origFetch = window.fetch;
  window.fetch = async function(url, opts){
    if(url === '/api/config' && (!opts || opts.method !== 'POST')){
      return { json: async ()=> JSON.parse(JSON.stringify(simCfg)) };
    }
    if(url === '/api/config' && opts && opts.method === 'POST'){
      Object.assign(simCfg, JSON.parse(opts.body));
      simSnake = simSnake.map(c => c % simCfg.numColors);
      return { json: async ()=> ({ok:true}) };
    }
    if(url === '/api/wifi'){
      Object.assign(simCfg, JSON.parse(opts.body));
      return { json: async ()=> ({ok:true}) };
    }
    if(url === '/api/status'){
      return { json: async ()=> ({
        state: simState, wave: simWave, endless: simCfg.endlessMode,
        score: simScore, best: simBest, left: simSnake.length,
        ip: '192.168.1.42 (Preview)', ssid: 'Home-WiFi (SmartIoT)',
        rssi: -52, wifiState: 'CONNECTED', uptime: '00:14:28',
        hostname: 'neonblast', mac: 'A0:76:4E:12:34:56', reconnects: 0,
        btns: simBtns.slice(0, simCfg.numColors),
        strip: buildSimStrip()
      })};
    }
    if(url.startsWith('/api/cmd?a=')){
      const q = url.split('/api/cmd?a=')[1];
      if(q === 'start') { simScore = 0; spawnSimWave(1); }
      else if(q === 'test') { simState = 'LED TEST'; testUntil = Date.now() + 4000; }
      else if(q.startsWith('press&c=')){
        const c = Number(q.split('c=')[1]);
        simBtns[c] = 1; setTimeout(()=>{ simBtns[c]=0; }, 160);
        if(simState !== 'PLAYING') { simScore = 0; spawnSimWave(1); }
        else if(simSnake.length > 0){
          simShots.push({pos: 0, c: c});
        }
      } else if(q.startsWith('flash&hex=')){
        flashRgb = '#' + q.split('hex=')[1];
        flashUntil = Date.now() + 700;
      } else if(q === 'factory'){
        location.reload();
      }
      return { json: async ()=> ({ok:true}) };
    }
    return origFetch(url, opts);
  };
})();
</script>"""

preview_html = html.replace("<script>", mock_js + "\n<script>", 1)
out_path = os.path.join(ROOT, "portal_preview.html")
with open(out_path, "w", encoding="utf-8") as fp:
    fp.write(preview_html)
print("Generated:", out_path)
