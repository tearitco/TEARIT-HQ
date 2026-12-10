#!/usr/bin/env node
// NB chrome worker: framed NB protocol over stdin/stdout, drives headless Chromium
// via Puppeteer. DEPENDENCY: requires Node + Puppeteer + Chromium. Not the
// default NB worker (QuickJS nb_js_worker.+x is default); selected by NB_JS_WORKER
// or NB_BROWSER_WORKER_AUTO=1 + NB_BROWSER_WORKER_DOMAINS.
import fs from 'fs';
import crypto from 'crypto';
import path from 'path';
import {createRequire} from 'module';
const require = createRequire(process.cwd() + '/package.json');
let puppeteer;
try { puppeteer = require('puppeteer'); } catch(e){ puppeteer = (await import('puppeteer')).default; }

const MAX_FRAME = 1 << 21;
function clog(msg){ try{ if(process.env.NBW_CONSOLE) fs.appendFileSync(process.env.NBW_CONSOLE, String(msg)+'\n'); }catch(_e){} process.stderr.write(String(msg)+'\n'); }
function sendFrame(payload){
  const s=String(payload ?? '');
  if(!s){ clog('DBG|send.empty.skip'); return; }
  const buf=Buffer.from(s,'utf8');
  const kind=s.slice(0, s.indexOf('\n')>=0 ? s.indexOf('\n') : Math.min(16,s.length)).slice(0,16);
  if(process.env.NBW_FRAME_DEBUG) clog('DBG|send|'+kind+'|'+buf.length);
  process.stdout.write(Buffer.from(String(buf.length).padStart(6,'0')+'\n','utf8'));
  process.stdout.write(buf);
  process.stdout.write(Buffer.from('\n'));
}
function sendStatus(s){ sendFrame('STATUS '+s); }
async function exportCookies(){
  try{
    const jar=process.env.NB_CURL_COOKIES_FILE;
    if(!jar || !page) return;
    const cookies=await page.cookies();
    if(!cookies || !cookies.length) return;
    let lines=['# Netscape HTTP Cookie File'];
    try{ const old=fs.readFileSync(jar,'utf8').split(/\r?\n/); for(const l of old){ if(l && !l.startsWith('#')) lines.push(l); } }catch(_e){}
    // merge: replace same domain+path+name
    const map=new Map();
    for(const l of lines){ if(l.startsWith('#')) continue; const f=l.split('\t'); if(f.length>=7) map.set(f[0]+'|'+f[2]+'|'+f[5], l); }
    for(const c of cookies){
      const dom=c.domain||''; const flag=dom.startsWith('.')?'TRUE':'FALSE';
      const exp=c.session?0:Math.floor(c.expires||0);
      const key=dom+'|'+(c.path||'/')+'|'+(c.name||'');
      map.set(key, [dom,flag,c.path||'/',c.secure?'TRUE':'FALSE',String(exp),c.name||'',c.value||''].join('\t'));
    }
    const out=['# Netscape HTTP Cookie File'];
    for(const v of map.values()) out.push(v);
    fs.writeFileSync(jar, out.join('\n')+'\n');
    clog('DBG|cookies.export|'+cookies.length+'|'+jar);
  }catch(e){ clog('DBG|cookies.err|'+String(e&&e.message||e)); }
}

let browser=null, page=null, href='', title='';
async function ensureBrowser(){
  if(browser) return;
  browser = await puppeteer.launch({headless:'new', args:['--no-sandbox','--disable-setuid-sandbox']});
}
async function emitRender(){
  if(!page) return;
  try{
    const t=await page.title();
    const safe=(t||'').replace(/\|/g,' ').replace(/[\r\n]/g,' ').slice(0,300);
    let finalUrl=href;
    try{ finalUrl=await page.url(); }catch(_e){}
    let rows=[];
    try{
      rows = await page.evaluate(() => {
        const out=[];
        const clean=s=>String(s||'').replace(/\s+/g,' ').trim();
        const seen=new Set();
        const roots=[];
        const addRoot=(root, base)=>{ if(root) roots.push({root, base: base||document.baseURI}); };
        addRoot(document, document.baseURI);
        // same-origin iframes + open shadow roots (bounded)
        for(let ri=0; ri<roots.length && ri<20; ri++){
          const {root} = roots[ri];
          const all = Array.from((root.querySelectorAll?root.querySelectorAll('*'):[])).slice(0,1500);
          for(const el of all){
            if(el.shadowRoot) addRoot(el.shadowRoot, root.baseURI||document.baseURI);
            if((el.tagName||'').toLowerCase()==='iframe'){
              try{ const d=el.contentDocument; if(d) addRoot(d, d.baseURI||document.baseURI); }catch(_e){}
            }
            if(roots.length>=20) break;
          }
        }
        const qsa=(sel)=>{ const a=[]; for(const {root} of roots){ try{ a.push(...Array.from(root.querySelectorAll(sel))); }catch(_e){} } return a; };
        const blocks = qsa('h1,h2,h3,h4,h5,h6,p,li,td,th,pre,blockquote,figcaption,label,article,section');
        for(const el of blocks){
          const txt=clean(el.innerText||el.textContent||'');
          if(txt.length<2 || txt.length>500) continue;
          const k='T|'+txt;
          if(seen.has(k)) continue; seen.add(k);
          out.push({k:'TEXT', v:txt.slice(0,500)});
          if(out.length>=120) break;
        }
        const links = qsa('a[href]');
        for(const a of links){
          let h=a.getAttribute('href')||''; if(!h) continue;
          const base=(a.ownerDocument&&a.ownerDocument.baseURI)||document.baseURI;
          try{ h=new URL(h, base).href; }catch(_e){ continue; }
          if(!/^https?:/i.test(h)) continue;
          const txt=clean(a.innerText||a.textContent||a.getAttribute('aria-label')||h).slice(0,200);
          const k='L|'+h+'|'+txt;
          if(seen.has(k)) continue; seen.add(k);
          out.push({k:'LINK', h:h.slice(0,1000), v:txt});
          if(out.length>=220) break;
        }
        const imgs = qsa('img[src]');
        for(const im of imgs){
          let src=im.getAttribute('src')||''; if(!src) continue;
          const base=(im.ownerDocument&&im.ownerDocument.baseURI)||document.baseURI;
          try{ src=new URL(src, base).href; }catch(_e){ continue; }
          if(!/^https?:/i.test(src)) continue;
          const alt=clean(im.getAttribute('alt')||'').slice(0,200);
          const k='I|'+src;
          if(seen.has(k)) continue; seen.add(k);
          out.push({k:'IMG', h:src.slice(0,1000), v:alt});
          if(out.length>=260) break;
        }
        const formEls = qsa('input,textarea,select,button');
        for(const el of formEls){
          const tag=(el.tagName||'').toLowerCase();
          const form=el.form;
          let action=''; let method='get';
          const base=(el.ownerDocument&&el.ownerDocument.baseURI)||document.baseURI;
          try{ action=form ? new URL(form.getAttribute('action')||'', base).href : base; }catch(_e){ action=String(base||''); }
          try{ method=String((form?(form.getAttribute('method')||'get'):'get')).toLowerCase(); }catch(_e){ method='get'; }
          if(tag==='button' || (tag==='input' && ['submit','button','image'].includes(String(el.type||'').toLowerCase()))){
            const type=String(el.type||'submit').toLowerCase();
            if(type==='button') continue;
            const lab=clean(el.innerText||el.value||el.getAttribute('aria-label')||'Submit').slice(0,200);
            out.push({k:'BUTTON', action:action.slice(0,1000), method:method.slice(0,16), v:lab||'Submit'});
          } else if(tag==='select'){
            const name=clean(el.getAttribute('name')||'').slice(0,200);
            if(!name) continue;
            const opts=Array.from(el.options||[]);
            for(const o of opts){
              const val=clean(o.value||o.textContent||'').slice(0,500);
              const lab=clean(o.textContent||o.value||'').slice(0,200);
              out.push({k:'SELECT', name, val, lab, sel:o.selected?1:0});
              if(out.length>=320) break;
            }
            out.push({k:'SELECTEND', name});
          } else if(tag==='input' || tag==='textarea'){
            const name=clean(el.getAttribute('name')||'').slice(0,200);
            if(!name) continue;
            let type=String(el.type||'text').toLowerCase(); if(tag==='textarea') type='textarea';
            const ph=clean(el.getAttribute('placeholder')||'').slice(0,200);
            const req=el.hasAttribute('required')?1:0;
            if(['text','search','email','url','number','tel','password','textarea'].includes(type)){
              const val=type==='password' ? '' : clean(el.value||'').slice(0,500);
              out.push({k:'INPUT', name, type, val, ph, req});
            } else if(['checkbox','radio'].includes(type)){
              out.push({k:'TOGGLE', name, type, checked:el.checked?1:0, val:clean(el.value||'on').slice(0,200)});
            } else if(type==='hidden'){
              out.push({k:'HIDDEN', name, val:clean(el.value||'').slice(0,500)});
            }
          }
          if(out.length>=320) break;
        }
        return out;
      });
    }catch(_e){}
    // cross-origin iframes: extract from each frame separately
    try{
      const seenK=new Set((rows||[]).map(r=>r.k+'|'+(r.v||r.h||r.name||'')));
      for(const f of (page.frames? page.frames():[])){
        try{
          if(f===page.mainFrame()) continue;
          const fr = await f.evaluate(() => {
            const out=[]; const clean=s=>String(s||'').replace(/\s+/g,' ').trim();
            const blocks = Array.from(document.querySelectorAll('h1,h2,h3,p,li,a[href],img[src],input,textarea,select,button')).slice(0,300);
            for(const el of blocks){
              const tag=(el.tagName||'').toLowerCase();
              if(['h1','h2','h3','p','li'].includes(tag)){
                const txt=clean(el.innerText||el.textContent||''); if(txt.length<2||txt.length>400) continue;
                out.push({k:'TEXT',v:txt.slice(0,400)});
              } else if(tag==='a'){
                let h=el.getAttribute('href')||''; if(!h) continue; try{h=new URL(h,document.baseURI).href;}catch(_e){continue;} if(!/^https?:/i.test(h)) continue;
                out.push({k:'LINK',h:h.slice(0,1000),v:clean(el.innerText||el.textContent||h).slice(0,200)});
              } else if(tag==='img'){
                let src=el.getAttribute('src')||''; if(!src) continue; try{src=new URL(src,document.baseURI).href;}catch(_e){continue;} if(!/^https?:/i.test(src)) continue;
                out.push({k:'IMG',h:src.slice(0,1000),v:clean(el.getAttribute('alt')||'').slice(0,200)});
              }
              if(out.length>=80) break;
            }
            return out;
          });
          for(const r of (fr||[])){
            const k=r.k+'|'+(r.v||r.h||r.name||'');
            if(seenK.has(k)) continue; seenK.add(k);
            rows.push(r);
            if(rows.length>=360) break;
          }
        }catch(_e){}
        if((rows||[]).length>=360) break;
      }
    }catch(_e){}
    let render='RENDER\nURL|'+String(finalUrl||href).replace(/[\r\n|]/g,' ').slice(0,1000)+'\n';
    if(safe) render+='TITLE|'+safe+'\n';
    for(const r of (rows||[])){
      if(r.k==='TEXT') render+='TEXT|'+String(r.v||'').replace(/\|/g,' ').replace(/[\r\n]/g,' ').slice(0,500)+'\n';
      else if(r.k==='LINK') render+='LINK|'+String(r.h||'').replace(/[\r\n|]/g,' ').slice(0,1000)+'|'+String(r.v||'').replace(/\|/g,' ').replace(/[\r\n]/g,' ').slice(0,200)+'\n';
      else if(r.k==='IMG') render+='IMG|'+String(r.h||'').replace(/[\r\n|]/g,' ').slice(0,1000)+'|'+String(r.v||'').replace(/\|/g,' ').replace(/[\r\n]/g,' ').slice(0,200)+'\n';
      else if(r.k==='INPUT') render+='INPUT|'+String(r.name||'').replace(/[\r\n|]/g,' ').slice(0,200)+'|'+String(r.type||'text').replace(/[\r\n|]/g,' ').slice(0,32)+'|'+String(r.val||'').replace(/[\r\n|]/g,' ').slice(0,500)+'|'+String(r.ph||'').replace(/[\r\n|]/g,' ').slice(0,200)+'|'+(r.req?1:0)+'\n';
      else if(r.k==='TOGGLE') render+='INPUT|'+String(r.name||'').replace(/[\r\n|]/g,' ').slice(0,200)+'|'+String(r.type||'checkbox').replace(/[\r\n|]/g,' ').slice(0,32)+'|'+(r.checked?'checked':'')+'|'+String(r.val||'on').replace(/[\r\n|]/g,' ').slice(0,200)+'\n';
      else if(r.k==='HIDDEN') render+='HIDDEN|'+String(r.name||'').replace(/[\r\n|]/g,' ').slice(0,200)+'|'+String(r.val||'').replace(/[\r\n|]/g,' ').slice(0,500)+'\n';
      else if(r.k==='SELECT') render+='SELECT|'+String(r.name||'').replace(/[\r\n|]/g,' ').slice(0,200)+'|'+String(r.val||'').replace(/[\r\n|]/g,' ').slice(0,500)+'|'+String(r.lab||'').replace(/[\r\n|]/g,' ').slice(0,200)+'|'+(r.sel?1:0)+'\n';
      else if(r.k==='SELECTEND') render+='SELECTEND|'+String(r.name||'').replace(/[\r\n|]/g,' ').slice(0,200)+'\n';
      else if(r.k==='BUTTON') render+='BUTTON|'+String(r.action||'').replace(/[\r\n|]/g,' ').slice(0,1000)+'|'+String(r.method||'get').replace(/[\r\n|]/g,' ').slice(0,16)+'|'+String(r.v||'Submit').replace(/[\r\n|]/g,' ').slice(0,200)+'\n';
      if(render.length>60000) break;
    }
    sendFrame(render);
  }catch(_e){}
}

function buildMultipart(postBody, multipartSpec){
  const boundary = '----nbform' + crypto.randomBytes(12).toString('hex');
  const chunks=[];
  const push=s=>chunks.push(Buffer.from(s,'utf8'));
  const addField=(name,val)=>{ push(`--${boundary}\r\nContent-Disposition: form-data; name="${String(name).replace(/"/g,'%22')}"\r\n\r\n${String(val)}\r\n`); };
  try{
    const params=new URLSearchParams(String(postBody||''));
    for(const [k,v] of params.entries()) addField(k,v);
  }catch(_e){}
  const specs=String(multipartSpec||'').split('\x1f').filter(Boolean);
  for(const spec of specs){
    const eq=spec.indexOf('=');
    if(eq<=0) continue;
    const name=spec.slice(0,eq);
    const fpath=spec.slice(eq+1);
    let data=Buffer.alloc(0);
    try{ data=fs.readFileSync(fpath); }catch(_e){ data=Buffer.alloc(0); }
    const fname=path.basename(fpath||'upload.bin');
    push(`--${boundary}\r\nContent-Disposition: form-data; name="${String(name).replace(/"/g,'%22')}"; filename="${String(fname).replace(/"/g,'%22')}"\r\nContent-Type: application/octet-stream\r\n\r\n`);
    chunks.push(data);
    push('\r\n');
  }
  push(`--${boundary}--\r\n`);
  return {contentType:'multipart/form-data; boundary='+boundary, body:Buffer.concat(chunks)};
}

async function doLoad(url, html, pagejs, method, postBody, multipartSpec, vw, vh){
  clog('DBG|LOAD|'+String(url||'')+'|cf='+String(String(pagejs||'').includes('_cf_chl_opt'))+'|jslen='+String((pagejs||'').length));
  await ensureBrowser();
  if(page){ try{ await page.close(); }catch(_e){} page=null; }
  page = await browser.newPage();
  // Viewport from the LOAD pane dims (parts[6]/[7]): the manager already
  // sends its content-pane size; without this the worker laid out at
  // puppeteer's 800x600 default while NB painted at ~438px, so wraps and
  // geometry never matched the pane (measured 2026-12-09 in nb_gbcr).
  try{
    const w = Math.max(200, Math.min(4000, parseInt(vw,10) || 0));
    const h = Math.max(200, Math.min(4000, parseInt(vh,10) || 0));
    if(w > 0 && h > 0) await page.setViewport({width:w, height:h});
  }catch(_e){}
  href = String(url||'');
  clog('DBG|href|'+href);
  await page.setUserAgent('Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36');
  page.on('console', msg=>clog('LOG|'+msg.type()+'|'+msg.text()));
  page.on('pageerror', e=>clog('DBG|pageerror|'+String(e&&e.stack||e)));
  page.on('dialog', async (d)=>{ try{ clog('DBG|dialog|'+d.type()); await d.dismiss(); }catch(_e){} });
  page.on('popup', async (p)=>{ try{ const np=await p; if(np){ page=np; clog('DBG|popup.switched'); page.on('console', msg=>clog('LOG|'+msg.type()+'|'+msg.text())); page.on('pageerror', e=>clog('DBG|pageerror|'+String(e&&e.stack||e))); page.on('dialog', async (d)=>{ try{ clog('DBG|dialog|'+d.type()); await d.dismiss(); }catch(_e){} }); } }catch(_e){ clog('DBG|popup.err|'+String(_e&&_e.message||_e)); } });
  page.on('requestfailed', r=>{ const u=r.url(); if(u.includes('challenge-platform')) clog('DBG|reqfail|'+u.slice(0,180)); });
  page.on('response', r=>{ const u=r.url(); if(u.includes('challenge-platform')) clog('DBG|cp.res|'+r.status()+'|'+u.slice(0,180)); });
  try {
    const cfChallenge = String(pagejs||'').includes('_cf_chl_opt');
    const live = (!(html && String(html).length>0) && !(pagejs && String(pagejs).trim())) || (cfChallenge && !(html && String(html).length>0));
    if(live){
      const hasPost = String(method||'GET').toUpperCase()==='POST' && (String(postBody||'').length>0 || String(multipartSpec||'').length>0);
      if(hasPost){
        await page.setRequestInterception(true);
        let postSent=false;
        let mp=null;
        if(String(multipartSpec||'').length>0) { try{ mp=buildMultipart(postBody, multipartSpec); }catch(_e){ mp=null; } }
        page.on('request', async (r)=>{
          try{
            const u=r.url();
            if(u.includes('challenge-platform')) clog('DBG|cp.req|'+r.method()+'|'+u.slice(0,180));
            if(r.isInterceptResolutionHandled()) return;
            if(!postSent && r.isNavigationRequest() && (r.resourceType()==='document')){
              postSent=true;
              const headers = Object.assign({}, r.headers());
              if(mp){ headers['content-type']=mp.contentType; await r.continue({method:'POST', postData:mp.body.toString('binary'), headers}); }
              else { headers['content-type']=headers['content-type'] || 'application/x-www-form-urlencoded'; await r.continue({method:'POST', postData:String(postBody), headers}); }
              return;
            }
            await r.continue();
          }catch(_e){ try{ if(!r.isInterceptResolutionHandled()) await r.continue(); }catch(_e2){} }
        });
      } else {
        page.on('request', r=>{ const u=r.url(); if(u.includes('challenge-platform')) clog('DBG|cp.req|'+r.method()+'|'+u.slice(0,180)); });
      }
      await page.goto(href, {waitUntil:'domcontentloaded', timeout:45000});
      // CF/browser-owned nav: wait for interstitial to resolve, then emit RENDER.
      for(let i=0;i<30;i++){
        try{
          const t=await page.title();
          if(t && !/Just a moment|Attention Required/i.test(t)) break;
        }catch(_e){}
        await new Promise(r=>setTimeout(r,1000));
      }
      // allow CF oneshot/set-cookie to settle before exporting
      await new Promise(r=>setTimeout(r,2000));
      await exportCookies();
      await emitRender();
      // Send STATUS immediately after RENDER. Post-render page calls (title/cookies)
      // can hang on some browser-owned pages and block the manager waiting for STATUS.
      sendStatus('ok');
      try{ title = await Promise.race([page.title().catch(()=>''), new Promise(r=>setTimeout(()=>r(title||''), 3000))]); }catch(_e){}
      return;
    } else {
      await page.setRequestInterception(true);
      page.on('request', async (r)=>{
        try{
          const u=r.url();
          if(u.includes('challenge-platform')) clog('DBG|cp.req|'+r.method()+'|'+u.slice(0,180));
          if(r.isInterceptResolutionHandled()) return;
          if((r.resourceType()==='document') && (u===href || u===href+'/' || u.split('#')[0].split('?')[0]===href.split('#')[0].split('?')[0])){
            const body = (html && String(html).length>0) ? String(html) : '<!doctype html><html><head><meta charset="utf-8"></head><body></body></html>';
            await r.respond({status:200, contentType:'text/html; charset=utf-8', body});
          } else {
            await r.continue();
          }
        }catch(_e){ try{ if(!r.isInterceptResolutionHandled()) await r.continue(); }catch(_e2){} }
      });
      await page.goto(href, {waitUntil:'domcontentloaded', timeout:30000});
      if(pagejs && String(pagejs).trim()) { try{ await page.evaluate(String(pagejs)); }catch(e){ clog('DBG|pagejs.err|'+String(e&&e.message||e)); } }
    }
    await exportCookies();
    try{ title = await Promise.race([page.title().catch(()=>''), new Promise(r=>setTimeout(()=>r(title||''), 3000))]); }catch(_e){}
  } catch(e){ clog('DBG|load.err|'+String(e&&e.message||e)); }
  sendStatus('ok');
}
async function doEval(code){
  if(!page){ sendStatus('err no page'); return; }
  try{
    const r = await page.evaluate((c)=>{ try{ return (0,eval)(c); }catch(e){ return 'ERR:'+String(e&&e.stack||e); } }, String(code||''));
    const s = typeof r==='string'?r:JSON.stringify(r);
    clog('DBG|EVAL.ok|'+String(s).slice(0,4000));
    await emitRender();
    sendStatus('ok');
  }catch(e){ clog('DBG|EVAL.err|'+String(e&&e.stack||e)); sendStatus('err'); }
}
async function doShot(arg){
  if(!page){ sendStatus('err no page'); return; }
  const out = String(arg||'').trim() || '/tmp/nb_chrome_shot.png';
  try{
    await page.screenshot({path: out, fullPage: false});
    clog('DBG|SHOT.ok|'+out);
    sendStatus('ok '+out);
  }catch(e){ clog('DBG|SHOT.err|'+String(e&&e.stack||e)); sendStatus('err'); }
}
async function doQuit(){
  try{ sendStatus('ok'); }catch(_e){}
  try{ if(page) await page.close(); }catch(_e){} page=null;
  try{ if(browser) await browser.close(); }catch(_e){} browser=null;
  process.exit(0);
}

let inBuf=Buffer.alloc(0);
function feed(c){ inBuf=Buffer.concat([inBuf,c]); }
function tryRead(){
  while(inBuf.length>0&&inBuf[0]===10) inBuf=inBuf.slice(1);
  if(inBuf.length<7) return null;
  const le=inBuf.indexOf(10); if(le<0) return null;
  const hdr=inBuf.slice(0,le).toString('utf8').trim();
  if(!/^\d+$/.test(hdr)){
    if(process.env.NBW_FRAME_DEBUG) clog('DBG|recv.bad_hdr|'+JSON.stringify(hdr.slice(0,40)));
    inBuf=inBuf.slice(le+1); return null;
  }
  const n=parseInt(hdr,10);
  if(n<0||n>MAX_FRAME){
    if(process.env.NBW_FRAME_DEBUG) clog('DBG|recv.bad_len|'+hdr);
    inBuf=inBuf.slice(le+1); return null;
  }
  const need=le+1+n; if(inBuf.length<need) return null;
  let p=inBuf.slice(le+1,need).toString('utf8');
  let rest=inBuf.slice(need); if(rest.length>0&&rest[0]===10) rest=rest.slice(1);
  inBuf=rest;
  if(process.env.NBW_FRAME_DEBUG) clog('DBG|recv|'+n+'|'+p.slice(0,24).replace(/\n/g,'\\n'));
  return p;
}
async function handleFrame(frame){
  if(frame.startsWith('LOAD\n')){
    const parts=frame.split('\n');
    const pageJsPath=parts[1]||''; const url=parts[3]||'';
    const method=(parts[9]||'GET').trim().toUpperCase();
    const postBody=parts[10]||'';
    const multipartSpec=parts[11]||'';
    let pageJs='';
    try{ if(pageJsPath && fs.existsSync(pageJsPath)) pageJs=fs.readFileSync(pageJsPath,'utf8'); else pageJs=pageJsPath; }catch(_e){ pageJs=''; }
    await doLoad(url, '', pageJs, method, postBody, multipartSpec, parts[6], parts[7]);
  } else if(frame.startsWith('EVENT\n')){
    const parts=frame.split('\n');
    let selector=parts[1]||'';
    const type=(parts[2]||'click').trim().toLowerCase();
    // Optional frame scope: "frame=<name|url-substr|index>|||<selector>"
    let frameScope='';
    if(selector.includes('|||')){
      const i=selector.indexOf('|||');
      frameScope=selector.slice(0,i).trim();
      selector=selector.slice(i+3);
      if(frameScope.toLowerCase().startsWith('frame=')) frameScope=frameScope.slice(6);
    }
    const frameMatches=(f, idx)=>{
      if(!frameScope) return true;
      if(String(idx)===frameScope) return true;
      try{ const n=f.name&&f.name(); if(n && n===frameScope) return true; }catch(_e){}
      try{ const u=f.url&&f.url(); if(u && u.includes(frameScope)) return true; }catch(_e){}
      return false;
    };
    const deepFind = async (sel)=>{
      const frames=page.frames ? page.frames() : [page];
      for(let i=0;i<frames.length;i++){
        const f=frames[i]; if(!f || !frameMatches(f,i)) continue;
        try{ const h=await f.$(sel); if(h) return {frame:f, handle:h}; }catch(_e){}
      }
      // shadow DOM/open roots fallback via evaluate in each frame
      for(let i=0;i<frames.length;i++){
        const f=frames[i]; if(!f || !frameMatches(f,i)) continue;
        try{
          const found = await f.evaluateHandle((s)=>{
            const walk=(root)=>{ try{ const el=root.querySelector(s); if(el) return el; }catch(_e){}
              const all=Array.from((root.querySelectorAll?root.querySelectorAll('*'):[])).slice(0,800);
              for(const n of all){ if(n.shadowRoot){ const r=walk(n.shadowRoot); if(r) return r; } }
              return null;
            };
            return walk(document);
          }, sel);
          const el = found.asElement ? found.asElement() : null;
          if(el) return {frame:f, handle:el, deep:true};
          try{ await found.dispose(); }catch(_e){}
        }catch(_e){}
      }
      return null;
    };
    try{
      if(page && selector){
        if(type==='click'){
          const beforePage = page;
          const beforeUrl = (()=>{ try{ return page.url(); }catch(_e){ return ''; } })();
          let beforeTitle=''; try{ beforeTitle = await page.title(); }catch(_e){}
          const navP = page.waitForNavigation({waitUntil:'domcontentloaded', timeout:4000}).catch(()=>null);
          let clicked=false;
          // Lazy/virtualized lists (YouTube related shelf) only put the target
          // in the DOM after scrolling: measured 2026-12-09, the selector
          // matched 0 nodes at load on a watch page. Retry with scroll
          // steps for a few seconds before giving up, and log the outcome
          // (this branch used to fail silently either way).
          for(let attempt=0; attempt<5 && !clicked; attempt++){
            if(attempt>0){
              try{ await page.evaluate((d)=>{ window.scrollBy(0,d); }, 600); }catch(_e){}
              await new Promise(r=>setTimeout(r,700));
            }
            let direct=null;
            if(!frameScope){
              try{ direct = await page.$(selector); }catch(_e){}
              if(direct){
                try{ await page.click(selector, {timeout:2000}); clicked=true; }catch(_e){}
              }
            }
            if(!clicked){
              try{
                const found = await deepFind(selector);
                if(found && found.handle){ await found.frame.evaluate(el => { try{ el.scrollIntoView({block:'center',inline:'nearest'}); }catch(_e){} el.click(); }, found.handle); clicked=true; }
              }catch(_e){}
            }
            if(!clicked && attempt===4){
              try{ clicked = await page.evaluate((sel)=>{ const t=String(sel||'').toLowerCase(); const nodes=Array.from(document.querySelectorAll('a,button,input,[role="button"],[onclick]')); for(const n of nodes){ const txt=(n.innerText||n.value||n.getAttribute('aria-label')||'').trim().toLowerCase(); if(txt && (txt===t || txt.includes(t))) { n.click(); return true; } } return false; }, selector); }catch(_e){}
            }
          }
          clog('DBG|EVENT.click|ok='+String(clicked)+'|from='+String(beforeUrl).slice(0,120));
          await new Promise(r=>setTimeout(r,300));
          // SPA pushState navigations may not fire waitForNavigation: poll
          // briefly for the URL/title to actually change after a click.
          // Title lags URL by a frame or two (measured 2026-12-09: render
          // right after nav carried the OLD title with the NEW url), so
          // require the title to change too, or settle 2 polls after the
          // URL change, before falling through to emitRender.
          if(page===beforePage && clicked){
            let sinceUrlChange=0;
            for(let i=0;i<8;i++){
              let u='', t='';
              try{ u=page.url(); }catch(_e){}
              if(!u || u===beforeUrl){ await new Promise(r=>setTimeout(r,500)); continue; }
              sinceUrlChange++;
              try{ t=await page.title(); }catch(_e){}
              if(t && t!==beforeTitle) break;
              if(sinceUrlChange>=2) break;
              await new Promise(r=>setTimeout(r,500));
            }
          }
          if(page !== beforePage){
            // Popup switched active page; give it a moment to settle.
            try{ await page.waitForNavigation({waitUntil:'domcontentloaded', timeout:1500}); }catch(_e){}
            await new Promise(r=>setTimeout(r,300));
          } else {
            const afterUrl = (()=>{ try{ return page.url(); }catch(_e){ return beforeUrl; } })();
            const beforeBase = String(beforeUrl||'').replace(/#.*$/,'');
            const afterBase = String(afterUrl||'').replace(/#.*$/,'');
            if(afterUrl !== beforeUrl && afterBase !== beforeBase) { await navP; await new Promise(r=>setTimeout(r,200)); }
          }
        } else if(type==='input' || type==='change'){
          const val=parts.slice(3).join('\n');
          let done=false;
          const setOnHandle = async (handle, f)=>{
            try{
              const tag = await f.evaluate(el=>el?el.tagName.toLowerCase():'', handle);
              if(tag==='select'){
                try{ await handle.select(String(val)); done=true; return; }catch(_e){}
              } else if(tag==='input'){
                const itype = await f.evaluate(el=>el?(el.type||'').toLowerCase():'', handle);
                if(itype==='checkbox' || itype==='radio'){
                  await f.evaluate((el,v)=>{ const want=(v==='1'||v==='true'||v==='checked'||v==='on'); if(el.checked!==want) el.click(); }, handle, String(val));
                  done=true; return;
                }
              }
            }catch(_e){}
            if(!done){
              try{ await handle.click({clickCount:3}); await f.keyboard.type(String(val)); done=true; }
              catch(_e){
                try{ await f.evaluate((el,v)=>{ el.value=v; el.dispatchEvent(new Event('input',{bubbles:true})); el.dispatchEvent(new Event('change',{bubbles:true})); }, handle, String(val)); done=true; }catch(_e2){}
              }
            }
          };
          try{
            const found = await deepFind(selector);
            if(found && found.handle) await setOnHandle(found.handle, found.frame);
          }catch(_e){}
          if(!done && !frameScope){
            try{ await page.focus(selector); await page.click(selector, {clickCount:3}); await page.keyboard.type(String(val)); done=true; }
            catch(_e){ await page.evaluate((sel,v)=>{ const el=document.querySelector(sel); if(!el) return; el.value=v; el.dispatchEvent(new Event('input',{bubbles:true})); el.dispatchEvent(new Event('change',{bubbles:true})); }, selector, String(val)); }
          }
          await new Promise(r=>setTimeout(r,200));
        } else if(type==='focus'){
          let done=false;
          let direct=null;
          if(!frameScope){ try{ direct = await page.$(selector); }catch(_e){} }
          if(direct){ try{ await page.focus(selector); done=true; }catch(_e){} }
          if(!done){ try{ const found=await deepFind(selector); if(found&&found.handle){ await found.frame.evaluate(el=>{ try{ el.scrollIntoView({block:'center',inline:'nearest'}); }catch(_e){} if(el&&el.focus) el.focus(); }, found.handle); done=true; } }catch(_e){} }
          if(!done && !frameScope){ try{ await page.evaluate((sel)=>{ const el=document.querySelector(sel); if(el) el.focus(); }, selector); }catch(_e){} }
        } else if(type==='blur'){
          let done=false;
          if(!frameScope){ try{ await page.evaluate((sel)=>{ const el=document.querySelector(sel); if(el) { el.blur(); return true; } return false; }, selector).then(v=>{done=!!v;}); }catch(_e){} }
          if(!done){ try{ const found=await deepFind(selector); if(found&&found.handle){ await found.frame.evaluate(el=>{ if(el&&el.blur) el.blur(); }, found.handle); done=true; } }catch(_e){} }
        } else {
          await new Promise(r=>setTimeout(r,200));
        }
      }
    }catch(e){ clog('DBG|EVENT.err|'+String(e&&e.message||e)); }
    await emitRender();
    sendStatus('ok');
  } else if(frame.startsWith('SCROLL\n')){
    const dy=parseInt(frame.split('\n')[1]||'0',10)||0;
    try{ if(page) await page.evaluate((d)=>{ window.scrollBy(0,d); }, dy); }catch(_e){}
    await new Promise(r=>setTimeout(r,150));
    await emitRender();
    sendStatus('ok');
  } else if(frame.startsWith('KEY\n')){
    const keyRaw=(frame.split('\n')[1]||'').trim();
    try{
      if(page && keyRaw){
        const parts=keyRaw.split('+').map(x=>x.trim()).filter(Boolean);
        const mods=new Set(['Control','Shift','Alt','Meta']);
        const hasMod = parts.length>1 && parts.slice(0,-1).every(p=>mods.has(p));
        if(hasMod){
          const k=parts[parts.length-1];
          for(const m of parts.slice(0,-1)) await page.keyboard.down(m);
          await page.keyboard.press(k);
          for(const m of parts.slice(0,-1).reverse()) await page.keyboard.up(m);
        } else {
          await page.keyboard.press(keyRaw);
        }
      }
    }catch(_e){}
    await new Promise(r=>setTimeout(r,150));
    await emitRender();
    sendStatus('ok');
  } else if(frame.startsWith('TYPE\n')){
    const txt=frame.slice(5).replace(/\n$/,'');
    try{ if(page && txt) await page.keyboard.type(txt); }catch(_e){}
    await new Promise(r=>setTimeout(r,150));
    await emitRender();
    sendStatus('ok');
  } else if(frame.startsWith('EVAL\n')){
    await doEval(frame.slice(5));
  } else if(frame.startsWith('SHOT\n')){
    await doShot(frame.slice(5));
  } else if(frame.trim()==='QUIT'){
    await doQuit();
  } else if(frame.startsWith('TICK')){
    sendStatus('ok');
  } else {
    sendStatus('ok');
  }
}
let queue=Promise.resolve();
process.stdin.on('data',c=>{ feed(c); let f; while((f=tryRead())!==null){ const fr=f; queue=queue.then(()=>handleFrame(fr)).catch(e=>clog('DBG|handle.err|'+String(e&&e.stack||e))); } });
process.stdin.on('end',()=>{ doQuit(); });
