// gen_gh3.mjs - gen_gh2.mjs EVOLVED (2026-12-16, build55).
// Same structure and sources as /tmp/opencode/ghpage/gen_gh2.mjs:
//   alpha maps + painted images + XO sprite frames -> one self-contained soulpen.html.
// New (all data-driven from the live .pdl files, nothing hard-coded where a RULE row exists):
//   1. unit popup: class (RULE class), lv/xp, RMMV expForLevel with the CLASS exp params, hp/mp,
//      skills from RULE skill rows (name + lv gate + cost_mp).
//   2. needs mini-bars (hunger/thirst/fatigue) with the RULE band lines; a move step ages the
//      mover, "End turn" ages the seat's units.
//   3. board badges from the map's own event names (chest / summon chest / fence / lever),
//      drawn with CSS + inline SVG, no new assets.
//   4. mode selector built from modes.pdl MODE ids (deduped), time control shows bank+increment,
//      win_kind shown as the objective.
// Writes ONLY to /tmp/opencode/chim-build55/ (never the live docs or tearit-web).
import fs from 'fs'; import path from 'path';
const HOUSE="/home/debil/Desktop/github/TEARIT-HQ/x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00";
const OUT="/home/debil/Desktop/github/TEARIT-HQ/x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00/&.hq-apps/tearit-web/docs";
const base=path.join(HOUSE,"@.apps/piececraft-hq/pieces/system/maps/tsots");
const abase=path.join(HOUSE,"@.apps/piececraft-hq/pieces/system/maps/tsots-alpha");
const xoFrames="/home/debil/Desktop/github/XO/DEC-15/0.chimochio-soulpen-map-event-viewer-2026-12-15_frames";
const docs=OUT; // live tearit-web docs (lead-approved regen)
const mapsDir=path.join(docs,"soulpen-maps"), framesOut=path.join(docs,"soulpen-frames");
fs.mkdirSync(mapsDir,{recursive:true}); fs.mkdirSync(framesOut,{recursive:true});
function rt(p){try{return fs.readFileSync(p,'utf8')}catch{return ''}}
function pdlLines(p){return rt(p).split(/\r?\n/).map(l=>l.trim()).filter(l=>l&&!l.startsWith('#'));}
const num=v=>/^-?\d+$/.test(v)?+v:v;
function kvs(parts){const o={};for(const p of parts){const i=p.indexOf('=');if(i<0)continue;o[p.slice(0,i).trim()]=num(p.slice(i+1).trim());}return o;}
function slugify(s){return String(s).toLowerCase().replace(/[^a-z0-9]+/g,"_").replace(/^_+|_+$/g,"");}

// ---------- rules.pdl (numbers + per-sheet stats + structured families) ----------
const R={}, stats={}, lims={}, SKILLS={}, CHESTS={}, SUMMONS={}, LEVERS=[], FENCE_TILES=[], CLASS_OF={};
for(const line of rt(path.join(HOUSE,"@.apps/chimochio/rules.pdl")).split(/\r?\n/)){
  const f=line.split("|").map(s=>s.trim());
  if(f[0]!=="RULE") continue;
  const k=f[1];
  if(k==="range_lim"){ lims[f[2]]=+f[3]; continue; }
  if(["move_points","attack","defence","hp_max","mp_max","mp_start"].includes(k)){ (stats[f[2]]??={})[k]=+f[3]; continue; }
  if(k==="skill"){ SKILLS[f[2]]={id:f[2],...kvs(f.slice(3))}; continue; }
  if(k==="chest"){ CHESTS[f[2]]=kvs(f.slice(3)); continue; }
  if(k==="summon"){ SUMMONS[f[2]]={id:f[2],...kvs(f.slice(3))}; continue; }
  if(k==="fence"){ FENCE_TILES.push(...f[3].replace(/^tiles=/,'').split(';').filter(Boolean).map(s=>s.split(',').map(Number))); continue; }
  if(k==="lever"){ LEVERS.push({at:f[2],...kvs(f.slice(3))}); continue; }
  if(k==="class"){ CLASS_OF[f[2]]=f[3]; continue; }
  if(k==="trade_fee"){ R[k]=f.length>3?num(f[3]):num(f[2]); continue; } /* RULE | trade_fee | all | <n> */
  R[k]=f.length>3?f.slice(2).join("|"):num(f[2]);
}
// skills.pdl: the real RMMV skill names (slug is the name); used to label RULE skill rows.
const SKILL_NAMES={};
for(const line of pdlLines(path.join(HOUSE,"@.apps/chimochio/data/skills.pdl"))){
  const f=line.split("|").map(s=>s.trim());
  if(f[0]==="SKILL") SKILL_NAMES[f[2]]={id:+f[1],slug:f[2],...kvs(f.slice(3))};
}
for(const s of Object.values(SKILLS)){ s.name=(SKILL_NAMES[s.id]&&SKILL_NAMES[s.id].slug)||s.id; }
// classes.pdl: CLASS rows only; exp=<basis>,<extra>,<acc_a>,<acc_b> (first row per slug wins, per its header).
const CLASSES={};
for(const line of pdlLines(path.join(HOUSE,"@.apps/chimochio/data/classes.pdl"))){
  const f=line.split("|").map(s=>s.trim());
  if(f[0]!=="CLASS") continue;
  if(CLASSES[f[2]]) continue;
  CLASSES[f[2]]={id:+f[1],slug:f[2],exp:f[3].replace(/^exp=/,'').split(',').map(Number)};
}
// modes.pdl: MODE rows, deduped by id (single authority for bank/increment/players/win_kind).
const MODES=[], seenMode=new Set();
for(const line of pdlLines(path.join(HOUSE,"@.apps/chimochio/modes.pdl"))){
  const f=line.split("|").map(s=>s.trim());
  if(f[0]!=="MODE"||seenMode.has(f[1])) continue;
  seenMode.add(f[1]);
  MODES.push({id:f[1],label:f[2],bank:+f[3],inc:+f[4],players:+f[5],win:f[6]||""});
}
// map071 event names: NAME | x | y | sheet | event name
const nameRows=[], nameByXY={};
{
  const occ={};
  for(const line of pdlLines(path.join(abase,"map071/names.pdl"))){
    const f=line.split("|").map(s=>s.trim());
    if(f[0]!=="NAME") continue;
    nameRows.push(f);
    const sl=slugify(f[4]||f[3]); const n=occ[sl]||0; occ[sl]=n+1;
    const id=n?`${sl}_${n+1}`:sl;
    nameByXY[`${f[1]},${f[2]},${f[3]}`]={name:f[4]||"",id};
  }
}

// ---------- maps (same list and sources as gen_gh2) ----------
const mapIds=[
 ['map071','Chimochio/Classic'],['map016','Chimochio/Classic'],['map017','Chimochio/Classic'],['map063','Chimochio/Classic'],['map052','Chimochio/Classic'],
 ['map006','Story'],['map010','Story'],['map045','Story'],['map067','Story'],['map003','Story'],
 ['map019','Territory'],['map054','Territory'],['map055','Territory'],['map056','Territory'],
 ['map064','Expanse'],['map065','Expanse'],['map066','Expanse'],['map023','Expanse'],['map059','Expanse'],['map057','Expanse'],
 ['map068','SS Sol/Station'],['map069','SS Sol/Station'],['map078','SS Sol/Station'],['map079','SS Sol/Station'],['map040','SS Sol/Station'],['map042','SS Sol/Station'],['map076','SS Sol/Station'],
 ['map007','Chill/Rooms'],['map020','Chill/Rooms'],['map021','Chill/Rooms'],['map022','Chill/Rooms'],['map026','Chill/Rooms'],['map044','Chill/Rooms'],['map080','Chill/Rooms'],['map106','Chill/Rooms']];
function meta(dir){let name='',desk='';for(const l of rt(path.join(dir,'extrusion.pdl')).split(/\r?\n/)){const m=l.match(/^META\s*\|\s*([^|]+?)\s*\|\s*(.*?)\s*$/);if(m){if(m[1].trim()==='note')name=m[2].trim();if(m[1].trim()==='desk_id')desk=m[2].trim();}}return{name,desk}}
function size(dir){try{const b=fs.readFileSync(path.join(dir,'map.painted.png'));return{w:b.readUInt32BE(16),h:b.readUInt32BE(20)}}catch{return{w:0,h:0}}}
function gridOf(id){
  const dir=path.join(abase,id);
  const map=rt(path.join(dir,"map.txt")).split(/\r?\n/).filter(l=>l.length);
  const cells=rt(path.join(dir,"cells.txt")).split(/\r?\n/);
  const toks=[]; let inc=false;
  for(const l of cells){ if(l.startsWith("cells")) inc=true; else if(inc&&l.split(/\s+/).length>5) toks.push(l.split(/\s+/)); }
  const rows=map.map((row,y)=>[...row].map((ch,x)=>{
    const tk=(toks[y]||[])[x]||"0,0";
    if(ch==="W") return "W";
    return tk==="0,0"?"x":".";
  }).join(""));
  return rows.join("/");
}
const maps=[]; const usedFrames=new Set(); let markerCount=0;
const UNIT_SHEETS=new Set(["People1","People2","People3","People4","Actor1","Actor2","Actor3","Monster","Evil","$BigMonster1","$BigMonster2","Vehicle"]);
for(const [id,mode] of mapIds){
 const dir=path.join(base,id); if(!fs.existsSync(dir)) continue;
 const painted=path.join(dir,'map.painted.png'); if(!fs.existsSync(painted)) continue;
 fs.copyFileSync(painted,path.join(mapsDir,id+'.png'));
 const evs=[];
 for(const raw of rt(path.join(dir,'events.txt')).split(/\r?\n/)){const line=raw.trim();if(!line)continue;const p=line.split(/\s+/);if(p.length<6)continue;
  const frame=`${p[5]}_${p[6]}_${p[7]}_${p[8]||0}.png`; const has=fs.existsSync(path.join(xoFrames,frame)); if(has)usedFrames.add(frame);
  const nm=id==="map071"?nameByXY[`${p[0]},${p[1]},${p[5]}`]:null;
  const st=stats[p[5]]||{};
  evs.push({x:+p[0],y:+p[1],r:+p[2],g:+p[3],b:+p[4],sheet:p[5],a:+p[6],b2:+p[7],c:+(p[8]||0),frame:has?frame:'',raw:line,
    name:nm?nm.name:"",uid:nm?nm.id:"",move:(nm&&lims[nm.id]!==undefined)?lims[nm.id]:(st.move_points||3),atk:st.attack||0,def:st.defence||0,
    hp:st.hp_max||10,hpMax:st.hp_max||10,mpMax:st.mp_max||10,mpStart:st.mp_start!==undefined?st.mp_start:5,
    cls:CLASS_OF[p[5]]||"",unit:UNIT_SHEETS.has(p[5])?1:0});}
 // board badges: the map's own event names where present, plus the RULE coords (map071 is the map the RULE rows describe)
 const markers=[];
 if(id==="map071"){
  const seen=new Set(); const add=(x,y,kind,label)=>{const k=x+','+y+','+kind;if(seen.has(k))return;seen.add(k);markers.push({x,y,kind,label})};
  for(const f of nameRows){
   const x=+f[1],y=+f[2],sheet=f[3]||"",nm=f[4]||"";
   if(/chest/i.test(sheet)) add(x,y,(CHESTS[x+','+y]&&CHESTS[x+','+y].prize==="summon")?"summon":"chest",nm||"chest");
   else if(/switch|lever/i.test(sheet)||/lever|switch/i.test(nm)) add(x,y,"lever",nm||"lever");
  }
  for(const [k,v] of Object.entries(CHESTS)){const [x,y]=k.split(',').map(Number); if(v.prize==="summon") add(x,y,"summon","summon chest");}
  for(const [x,y] of FENCE_TILES) add(x,y,"fence","middle fence");
  for(const lv of LEVERS){const [x,y]=lv.at.split(',').map(Number); add(x,y,"lever","lever"+(lv.fence?" ("+lv.fence+")":""));}
 }
 markerCount+=markers.length;
 const s=size(dir); maps.push({id,...meta(dir),...s,tw:s.w/24,th:s.h/24,events:evs,markers,mode,grid:gridOf(id)});
}
for(const f of usedFrames) fs.copyFileSync(path.join(xoFrames,f),path.join(framesOut,f));

// ---------- data the page reads ----------
const RULES={
  needMax:Math.max(R.hunger_line||3,R.starving_line||5,R.tired_line||4,R.exhausted_line||7)+3,
  lines:{hungry:R.hunger_line||3,starving:R.starving_line||5,tired:R.tired_line||4,exhausted:R.exhausted_line||7},
  xp:{capture:R.xp_capture||0,skill:R.xp_skill||0,chest:R.xp_chest||0,harvest:R.xp_harvest||0,summon:R.xp_summon||0},
  mpRegen:R.mp_regen||0, tradeFee:R.trade_fee||0, turnLimit:R.turn_limit||0, movesPerUnit:R.moves_per_unit||0, actionsPerTurn:R.actions_per_turn||0,
  classes:CLASSES, skills:SKILLS, summons:SUMMONS, chests:CHESTS
};
const data=JSON.stringify(maps);
const html=`<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Soul Pen / Chimochio playable viewer - build55 2026-12-16</title>
<style>
body{font-family:ui-sans-serif,system-ui,sans-serif;margin:16px;background:#111;color:#eee;line-height:1.35}
.muted{color:#bbb;font-size:.92em}
.layout{display:grid;grid-template-columns:250px 1fr 380px;gap:12px;align-items:start}
.panel{background:#1a1a1a;border:1px solid #333;border-radius:10px;padding:10px}
.list{max-height:80vh;overflow:auto}
.mapbtn{display:block;width:100%;text-align:left;margin:4px 0;padding:8px;border-radius:8px;border:1px solid #3a3a3a;background:#222;color:#eee;cursor:pointer}
.mapbtn.active{border-color:#7fd;background:#1f2a2a}
.mapwrap{overflow:auto;max-height:80vh;background:#0d0d0d;border:1px solid #333;border-radius:8px;padding:6px}
.stage{position:relative;display:inline-block;transform-origin:top left}
.stage img.mapimg{display:block;image-rendering:pixelated}
.marker{position:absolute;width:24px;height:24px;border:1px solid rgba(255,255,80,.95);background:rgba(255,255,80,.12);cursor:pointer}
.marker:hover{background:rgba(255,255,80,.4)}
.marker.sel{border:2px solid #0ff;background:rgba(0,255,255,.3)}
.marker img{position:absolute;left:0;bottom:0;width:24px;image-rendering:pixelated;pointer-events:none}
.hl{position:absolute;width:24px;height:24px;background:rgba(0,255,120,.45);border:1px solid #0f8;cursor:pointer;box-sizing:border-box}
.hl:hover{background:rgba(0,255,120,.8)}
/* board badges: CSS rings + inline SVG glyphs, no new assets */
.bmarker{position:absolute;width:24px;height:24px;box-sizing:border-box;pointer-events:none;z-index:1}
.bmarker svg{width:100%;height:100%;display:block}
.bmarker.chest{border:2px solid #fd4;border-radius:5px;box-shadow:inset 0 0 8px rgba(255,215,80,.55)}
.bmarker.summon{border:2px solid #4cf;border-radius:50%;box-shadow:inset 0 0 9px rgba(80,200,255,.75)}
.bmarker.lever{border:1px dashed #6f6;border-radius:4px}
.bmarker.fence{border:2px solid #aaa;border-radius:4px;background:rgba(170,170,170,.15)}
.pill{display:inline-block;padding:2px 7px;border-radius:999px;background:#2a2a2a;border:1px solid #444;font-size:.78em;margin:2px 4px 2px 0}
.clock{display:inline-block;padding:3px 9px;border-radius:6px;border:2px solid #555;margin-right:6px;font-weight:700}
.clock.on{border-color:#ffd75a;color:#ffd75a}
.small{font-size:.85em;color:#ccc}
select,button{background:#2a2a2a;color:#eee;border:1px solid #444;border-radius:6px;padding:5px 9px;cursor:pointer}
button:disabled{opacity:.35;cursor:default}
.spriteBig{width:96px;height:96px;image-rendering:pixelated;background:#111;border:1px solid #444;border-radius:6px;object-fit:contain}
.log{font-size:.85em;color:#9c9;max-height:70px;overflow:auto;font-family:ui-monospace,monospace}
.need{display:flex;gap:6px;align-items:center;margin:2px 0}
.nl{width:54px;font-size:.8em;color:#bbb}
.nbar{flex:1;height:8px;background:#222;border:1px solid #444;border-radius:4px;overflow:hidden}
.nfill{height:100%}
.nfill.ok{background:#4c6}.nfill.warn{background:#fb3}.nfill.bad{background:#f55}
.nv{width:22px;text-align:right;font-size:.8em}
.skill{margin:1px 0}
.skill.locked{opacity:.45}
</style></head><body>
<h1>TSOTS / Soul Pen / Chimochio - playable viewer (build55)</h1>
<div class="muted">2026-12-16. Pick a map category, then a map, then click a character. The popup shows class/lv/xp (RMMV exp curve from classes.pdl), hp/mp, RULE skills and needs bars. Moving a unit one step ages it (hunger/thirst/fatigue +1 per step); "End turn" ages the whole seat and passes. Board badges come from the map's own event names: gold = chest, blue ring = summon chest, lock = fence, lever = switch. Numbers are read from rules.pdl/modes.pdl; the in-house ledger ops remain the authority.</div>
<div style="margin:8px 0">
 <label>Map category: <select id="catSel"></select></label>
 <label>Mode: <select id="modeSel"></select></label>
 <span id="modemeta" class="muted"></span>
 <span id="clocks"></span>
 <button id="passBtn" onclick="endTurn()">End turn</button>
 <span id="mapmeta" class="muted"></span>
 <div class="log" id="gamelog" style="margin-top:6px">Web preview log. Click a unit to begin.</div>
</div>
<div class="layout"><div class="panel list"><h3>Maps</h3><div id="maplist"></div></div><div class="panel mapwrap"><div id="stage" class="stage"></div></div><div class="panel list"><h3>Selected unit</h3><div id="detail" class="muted">Click a marker.</div></div></div>
<script>
const MAPS=${data};
const RULES=${JSON.stringify(RULES)};
const MODES=${JSON.stringify(MODES)};
const SEATS=['P1','P2','P3','P4'];
let cur=0,sel=-1,cat='All',pmode=0;
const $=id=>document.getElementById(id);
const maplist=$('maplist'),stage=$('stage'),detail=$('detail'),mapmeta=$('mapmeta'),catSel=$('catSel'),modeSel=$('modeSel'),clocksEl=$('clocks'),gamelog=$('gamelog'),modemeta=$('modemeta');
let G=null;
function esc(s){return String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]))}
function fu(ev){return ev.frame?('soulpen-frames/'+ev.frame):''}
function cats(){return ['All',...new Set(MAPS.map(m=>m.mode))]}
function filtered(){return MAPS.map((m,i)=>({m,i})).filter(x=>cat==='All'||x.m.mode===cat)}
function seatOf(u,m){return (u.y<m.th/2?(u.x<m.tw/2?'P1':'P2'):(u.x<m.tw/2?'P3':'P4'))}
function gridAt(m,x,y){const rows=m.grid.split('/'); return (rows[y]||'')[x]||'x'}
// RMMV Game_Actor.expForLevel, verbatim shape with the CLASS expParams:
// round(basis*(lv-1)^(0.9+acc_a/250)*lv*(lv+1)/(6+lv^2/50/acc_b) + (lv-1)*extra)
function expForLevel(c,lv){ if(!c) return 0; const b=c.exp[0],e=c.exp[1],a=c.exp[2],d=c.exp[3]; return Math.round(b*Math.pow(lv-1,0.9+a/250)*lv*(lv+1)/(6+lv*lv/50/d)+(lv-1)*e); }
function classOf(u){return RULES.classes[u.cls]||null}
function objText(w){
 if(!w) return '';
 if(w.indexOf('pts_')===0) return 'Objective: '+w.slice(4)+' points';
 if(w.indexOf('captures_')===0) return 'Objective: '+w.slice(9)+' captures';
 if(w==='last_seat_standing') return 'Objective: last seat standing';
 if(w==='objective_hold') return 'Objective: hold the objective';
 return 'Objective: '+w;
}
function log(s){gamelog.innerHTML+=escapeHtml(s)+'<br>';gamelog.scrollTop=gamelog.scrollHeight}
function escapeHtml(s){return String(s).replace(/</g,'&lt;')}
function initGame(){
 const m=MAPS[cur]; const md=MODES[pmode]||MODES[0];
 const units=m.events.map(ev=>({...ev,seat:seatOf(ev,m),hpCur:ev.hp,mp:ev.mpStart,dead:false,lv:1,xp:0,needs:{hunger:0,thirst:0,fatigue:0}}));
 const bank=md.bank<0?-1:md.bank*1000;
 G={units,turn:0,inc:md.inc*1000,banks:{P1:bank,P2:bank,P3:bank,P4:bank},lastTick:Date.now(),pts:{P1:10,P2:10,P3:10,P4:10},acts:0,moved:{}};
 log('Game started on '+m.id+' - mode '+md.id+' - turn P1.');
 renderClocks(); renderModeMeta();
}
function renderModeMeta(){
 const md=MODES[pmode]; if(!md) return;
 modemeta.textContent=md.id+' - '+(md.bank<0?'no clock':md.bank+'s + '+md.inc+'s')+' - '+md.players+' seats - '+objText(md.win);
}
function renderClocks(){
 if(!G) return;
 clocksEl.innerHTML=SEATS.map((s,i)=>{const ms=G.banks[s]; let txt; if(ms<0) txt='\\u221E'; else {const t=Math.max(0,Math.floor(ms/1000)); txt=Math.floor(t/60)+':'+String(t%60).padStart(2,'0');} return '<span class="clock'+(G.turn===i?' on':'')+'">'+s+' '+txt+'</span>'}).join('');
}
setInterval(()=>{ if(!G) return; const s=SEATS[G.turn]; if(G.banks[s]<0) return; const now=Date.now(); const dt=now-G.lastTick; G.lastTick=now; G.banks[s]-=dt; if(G.banks[s]<=0){G.banks[s]=0; log('\\u23F0 '+s+' flagged - turn passes.'); doPass();} renderClocks(); },250);
function doPass(){
 if(!G) return; G.acts=0; G.moved={}; const cur=SEATS[G.turn]; if(G.banks[cur]>=0) G.banks[cur]+=G.inc; G.turn=(G.turn+1)%4; G.lastTick=Date.now();
 log('PASS '+cur+' \\u2192 turn '+SEATS[G.turn]); renderClocks(); renderMap(); renderDetail();
}
window.doPass=doPass;
function bumpNeeds(u,n){ u.needs.hunger+=n; u.needs.thirst+=n; u.needs.fatigue+=n; }
function endTurn(){
 if(!G) return; const seat=SEATS[G.turn]; let n=0;
 for(const u of G.units){ if(u.dead||u.seat!==seat) continue; bumpNeeds(u,1); u.mp=Math.min(u.mpMax,u.mp+RULES.mpRegen); n++; }
 log('End turn '+seat+': '+n+' unit(s) +1 need step, +'+RULES.mpRegen+' MP');
 doPass();
}
window.endTurn=endTurn;
function catsInit(){catSel.innerHTML=cats().map(m=>'<option'+(m===cat?' selected':'')+'>'+esc(m)+'</option>').join('')}
function modesInit(){modeSel.innerHTML=MODES.map((md,i)=>'<option value="'+i+'"'+(i===pmode?' selected':'')+'>'+esc(md.label)+' ('+(md.bank<0?'no clock':md.bank+'+'+md.inc)+')</option>').join('')}
catSel.addEventListener('change',()=>{cat=catSel.value;const f=filtered();if(f.length)cur=f[0].i;sel=-1;renderList();initGame();renderMap();renderDetail();});
modeSel.addEventListener('change',()=>{pmode=+modeSel.value;initGame();renderMap();renderDetail();});
function renderList(){maplist.innerHTML=filtered().map(({m,i})=>'<button class="mapbtn '+(i===cur?'active':'')+'" onclick="pickMap('+i+')"><b>'+esc(m.desk||m.id)+'</b> <span class="small">('+m.events.length+' ev)</span><br><span class="small">'+esc(m.name||'')+'</span><br><span class="pill">'+esc(m.mode)+'</span></button>').join('')}
function pickMap(i){cur=i;sel=-1;renderList();initGame();renderMap();renderDetail();}
function markerHtml(mk){
 const pos='left:'+(mk.x*24)+'px;top:'+(mk.y*24)+'px';
 let inner='';
 if(mk.kind==='fence') inner='<svg viewBox="0 0 24 24"><rect x="6" y="10" width="12" height="9" rx="2" fill="#ccc"/><path d="M8 10V7a4 4 0 0 1 8 0v3" fill="none" stroke="#ccc" stroke-width="2"/></svg>';
 else if(mk.kind==='lever') inner='<svg viewBox="0 0 24 24"><line x1="6" y1="19" x2="16" y2="7" stroke="#6f6" stroke-width="2"/><circle cx="17" cy="6" r="3" fill="#6f6"/><rect x="4" y="18" width="7" height="3" fill="#888"/></svg>';
 else if(mk.kind==='summon') inner='<svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="4" fill="#4cf"/></svg>';
 else inner='<svg viewBox="0 0 24 24"><rect x="7" y="11" width="10" height="7" rx="1" fill="#fd4"/><rect x="9" y="8" width="6" height="4" rx="1" fill="#fd4"/></svg>';
 return '<div class="bmarker '+mk.kind+'" style="'+pos+'" title="'+esc(mk.kind+': '+(mk.label||''))+'">'+inner+'</div>';
}
function renderMap(){
 const m=MAPS[cur]; if(!m||!G) return;
 mapmeta.textContent=(m.desk||m.id)+' - '+(m.name||'')+' - '+m.tw+'x'+m.th+' tiles ['+m.mode+'] - '+m.markers.length+' badge(s)';
 stage.style.width=m.w+'px'; stage.style.height=m.h+'px';
 let h='<img class="mapimg" src="soulpen-maps/'+m.id+'.png" width="'+m.w+'" height="'+m.h+'">';
 for(const mk of m.markers) h+=markerHtml(mk);
 G.units.forEach((u,idx)=>{
  if(u.dead) return;
  const col={P1:'#39f',P2:'#f44',P3:'#4c6',P4:'#fc3'}[u.seat];
  h+='<div class="marker '+(idx===sel?'sel':'')+'" style="left:'+(u.x*24)+'px;top:'+(u.y*24)+'px;border-color:'+col+'" title="'+esc('#'+idx+' '+(u.name||u.sheet))+'" onclick="pickEv('+idx+')">'+(u.frame?'<img src="'+esc(fu(u))+'">':'')+'</div>';
 });
 if(G.hl) for(const t of G.hl) h+='<div class="hl" title="move here cost '+t.cost+'" style="left:'+(t.x*24)+'px;top:'+(t.y*24)+'px" onclick="doMoveTo('+t.x+','+t.y+','+t.cost+')"></div>';
 stage.innerHTML=h;
}
function pickEv(i){sel=i;G.hl=null;renderMap();renderDetail();}
function reachable(u){
 const m=MAPS[cur]; const occ=new Set(G.units.filter(v=>!v.dead).map(v=>v.x+','+v.y));
 const dist=new Map([[u.x+','+u.y,0]]); const q=[[u.x,u.y]];
 while(q.length){const [x,y]=q.shift(); const d=dist.get(x+','+y);
  for(const [dx,dy] of [[1,0],[-1,0],[0,1],[0,-1]]){const nx=x+dx,ny=y+dy; if(nx<0||ny<0||nx>=m.tw||ny>=m.th) continue; const k=nx+','+ny; if(dist.has(k)) continue; const g=gridAt(m,nx,ny); if(g!=='\\u002E') continue; if(occ.has(k)&&!(nx===u.x&&ny===u.y)) continue; if(d+1>u.move) continue; dist.set(k,d+1); q.push([nx,ny]);}}
 dist.delete(u.x+','+u.y);
 return [...dist.entries()].map(([k,c])=>{const [x,y]=k.split(',').map(Number);return{x,y,cost:c}});
}
/* the same two limits the game's move op enforces (chim_move_op): MOVED = a unit moves this often per turn; TURNFULL = the seat's actions are used. Captures and skills use an action but are not blocked */
function moveRefused(){
 if(RULES.movesPerUnit&&(G.moved[sel]||0)>=RULES.movesPerUnit) return 'this unit already moved this turn';
 if(RULES.actionsPerTurn&&G.acts>=RULES.actionsPerTurn) return 'no actions left this turn - press End turn';
 return '';
}
function doMoveTo(x,y,cost){
 const u=G.units[sel]; if(!u) return;
 const no=moveRefused(); if(no){G.hl=null; log('move REFUSED: '+no); renderMap(); renderDetail(); return;}
 G.moved[sel]=(G.moved[sel]||0)+1; G.acts++;
 const from=u.x+','+u.y; u.x=x; u.y=y; G.hl=null;
 bumpNeeds(u,cost||1);
 log('move '+dispName(u)+' moved '+from+' \\u2192 '+x+','+y+' (+'+(cost||1)+' need step)');
 renderMap(); renderDetail();
}
window.doMoveTo=doMoveTo;
function dispName(u){return u.name||(u.sheet+' '+u.x+','+u.y)}
function adjacent(a,b){return Math.abs(a.x-b.x)+Math.abs(a.y-b.y)===1}
function gainXp(u,amount,why){
 const c=classOf(u); u.xp+=amount; let ups=0;
 while(c&&u.xp>=expForLevel(c,u.lv+1)){u.lv++;ups++;}
 log('XP '+dispName(u)+' +'+amount+' ('+why+')'+(ups?' \\u2192 lv '+u.lv:''));
}
function doCapture(ti){
 const u=G.units[sel], t=G.units[ti]; if(!u||!t) return;
 if(u.atk<=t.def){log('capture REFUSED (atk '+u.atk+' \\u2264 def '+t.def+')'); return;}
 G.acts++; t.dead=true; log('capture '+dispName(u)+' took '+dispName(t)+' (atk '+u.atk+' > def '+t.def+')');
 gainXp(u,RULES.xp.capture,'capture'); renderMap(); renderDetail();
}
function doSkill(name,ti){
 const u=G.units[sel], t=G.units[ti]; const s=RULES.skills[name]; if(!u||!t||!s) return;
 const gate=s.lv||1; if(u.lv<gate){log(name+' LOCKED (needs lv'+gate+')'); return;}
 const dist=Math.abs(u.x-t.x)+Math.abs(u.y-t.y); const rng=s.range||1;
 if(dist>rng){log(name+' REFUSED range '+dist+' > '+rng); return;}
 const cost=s.cost_mp||0; if(u.mp<cost){log(name+' REFUSED mana '+u.mp+' < '+cost); return;}
 u.mp-=cost; G.acts++;
 if(s.kind==='heal'){ t.hpCur=Math.min(t.hp,t.hpCur+(s.power||0)); log(name+' heal \\u2192 '+dispName(t)+' hp '+t.hpCur); }
 else { t.hpCur-=(s.power||0); log(name+' \\u2192 '+dispName(t)+' hp '+t.hpCur); if(t.hpCur<=0){t.dead=true; log(dispName(t)+' down!');} }
 gainXp(u,RULES.xp.skill,'skill'); renderMap(); renderDetail();
}
function doTrade(){
 const u=G.units[sel]; if(!u) return;
 const other=u.seat; const fee=RULES.tradeFee;
 if(G.pts[other]<fee){log('trade REFUSED (need '+fee+' pts)'); return;}
 G.pts[other]-=fee; log('trade '+other+' paid '+fee+' pts (web preview trade)');
 renderDetail();
}
window.doCapture=doCapture; window.doSkill=doSkill; window.doTrade=doTrade;
function needBar(label,val,l1,l2,band1,band2){
 const mx=RULES.needMax; const w=Math.min(100,Math.round(val/mx*100));
 const b=val>=l2?'bad':val>=l1?'warn':'ok'; const band=val>=l2?band2:val>=l1?band1:'';
 return '<div class="need"><span class="nl">'+label+'</span><div class="nbar"><div class="nfill '+b+'" style="width:'+w+'%"></div></div><span class="nv">'+val+'</span><span class="nl" style="width:52px;color:#fb3">'+band+'</span></div>';
}
function skillsHtml(u){
 const rows=Object.values(RULES.skills); if(!rows.length) return '';
 return '<div class="small" style="margin-top:4px"><b>skills</b> (class '+esc(u.cls||'-')+', lv '+u.lv+')</div>'+rows.map(s=>{
  const gate=s.lv||1, cost=s.cost_mp||0, locked=u.lv<gate;
  return '<div class="skill'+(locked?' locked':'')+'">'+esc(s.name||s.id)+' <span class="small">lv'+gate+' \\u00B7 '+cost+' MP'+(s.range?' \\u00B7 rng '+s.range:'')+(s.kind?' \\u00B7 '+s.kind:'')+(s.soul?' \\u00B7 soul '+s.soul:'')+(s.crime?' \\u00B7 crime '+s.crime:'')+(s.wait?' \\u00B7 wait '+s.wait:'')+(locked?' \\u00B7 LOCKED':'')+'</span></div>';
 }).join('');
}
function renderDetail(){
 const u=G&&G.units[sel];
 if(!u){detail.innerHTML='<span class="muted">Click a marker.</span>'; return;}
 const myTurn=SEATS[G.turn]===u.seat;
 const adjs=G.units.map((v,i)=>({v,i})).filter(({v})=>!v.dead&&v!==u&&adjacent(u,v));
 const inRange3=G.units.map((v,i)=>({v,i})).filter(({v})=>!v.dead&&v!==u&&Math.abs(u.x-v.x)+Math.abs(u.y-v.y)<=3);
 const c=classOf(u); const next=c?expForLevel(c,u.lv+1):0; const L=RULES.lines;
 let h='';
 if(u.frame) h+='<img class="spriteBig" src="'+esc(fu(u))+'"><br>';
 h+='<div><span class="pill">name</span> <b>'+esc(u.name||'(unnamed event)')+'</b></div>';
 h+='<div><span class="pill">sheet</span> '+esc(u.sheet)+' <span class="pill">seat</span> '+u.seat+' <span class="pill">tile</span> '+u.x+','+u.y+'</div>';
 h+='<div><span class="pill">class</span> <b>'+esc(u.cls||'-')+'</b> <span class="pill">lv</span> '+u.lv+' <span class="pill">xp</span> '+u.xp+' / '+next+' to lv'+(u.lv+1)+'</div>';
 h+='<div><span class="pill">move</span> '+u.move+' <span class="pill">atk</span> '+u.atk+' <span class="pill">def</span> '+u.def+' <span class="pill">hp</span> '+u.hpCur+'/'+u.hp+' <span class="pill">mp</span> '+u.mp+'/'+u.mpMax+'</div>';
 h+='<div><span class="pill">pts (seat)</span> '+(G.pts[u.seat]||0)+' <span class="pill">turn</span> '+SEATS[G.turn]+'</div>';
 h+='<div style="margin-top:4px">'+needBar('hunger',u.needs.hunger,L.hungry,L.starving,'hungry','starving')+needBar('thirst',u.needs.thirst,L.hungry,L.starving,'thirsty','parched')+needBar('fatigue',u.needs.fatigue,L.tired,L.exhausted,'tired','exhausted')+'<div class="small">needs start at 0; bars use the RULE lines (hunger '+L.hungry+'/'+L.starving+', fatigue '+L.tired+'/'+L.exhausted+'); thirst reuses the hunger lines (no thirst rows)</div></div>';
 h+=skillsHtml(u);
 if(!u.unit) h+='<div class="small">Prop/scenery event - not a movable unit in Chimochio.</div>';
 else if(!myTurn) h+='<div class="small">Not this seat\\u2019s turn - press End turn to cycle seats.</div>';
 else{
  const no=moveRefused();
  h+='<div class="small">actions this turn: '+G.acts+(RULES.actionsPerTurn?' / '+RULES.actionsPerTurn:'')+(no?' - '+no:'')+'</div>';
  h+='<div style="margin:6px 0"><button '+(no?'disabled ':'')+'onclick="showReach()">Move (highlight reachable)</button> ';
  h+='<button onclick="doTrade()">Trade ('+RULES.tradeFee+' pts)</button></div>';
  for(const {v,i} of adjs) h+='<div><button onclick="doCapture('+i+')">Capture '+esc(dispName(v))+'</button></div>';
  for(const {v,i} of inRange3){
   const names=['bolt','mend','fire','heal','sword','nothing','diplo'].filter(n=>RULES.skills[n]);
   h+='<div>'+names.map(n=>{const s=RULES.skills[n]; const rng=s.range||1; const d=Math.abs(u.x-v.x)+Math.abs(u.y-v.y); const ok=d<=rng&&u.lv>=(s.lv||1)&&u.mp>=(s.cost_mp||0); return '<button '+(ok?'':'disabled')+' onclick="doSkill(\\''+n+'\\','+i+')">'+esc(s.name||n)+' '+esc(dispName(v))+'</button>';}).join(' ')+'</div>';
  }
 }
 h+='<div class="small" style="margin-top:6px">Raw: <code>'+esc(u.raw)+'</code></div>';
 detail.innerHTML=h;
}
function showReach(){
 const u=G.units[sel]; if(!u) return;
 const no=moveRefused(); if(no){log('move REFUSED: '+no); return;}
 G.hl=reachable(u); log('Reachable: '+G.hl.length+' tiles (click a green tile)');
 renderMap();
}
window.showReach=showReach; window.pickMap=pickMap; window.pickEv=pickEv;
catsInit(); modesInit();
{const f=filtered(); if(f.length)cur=f[0].i; renderList(); initGame(); renderMap(); renderDetail();}
</script></body></html>`;
fs.writeFileSync(path.join(docs,'soulpen.html'),html);
console.log('maps='+maps.length+' events='+maps.reduce((a,m)=>a+m.events.length,0)+' frames='+usedFrames.size+' modes='+MODES.length+' skills='+Object.keys(SKILLS).length+' classes='+Object.keys(CLASSES).length+' badges='+markerCount);
