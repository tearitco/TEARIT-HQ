/* win_run.js (2026-12-08): runs the word-duel browser driver on WINDOWS (or anywhere with node and Chrome) and stops everything by exact handle, so no process is killed by name.
 *   node win_run.js <site folder> <chrome exe> <out folder> [port]
 * The site folder is a scratch copy of tearit-web/docs with driver_word.html, serve_hold.js and a signed chain/latest.txt beside it. Writes <out>/dump.html (the driver's <pre id="RESULT">) and, on the SAME port
 * (browser storage is per origin), <out>/arena_step7.png and <out>/ranch.png from the same Chrome profile. One Chrome at a time, a scratch profile under <out>. */
var cp = require('child_process'), fs = require('fs'), path = require('path'), site = process.argv[2], chrome = process.argv[3], out = process.argv[4], port = process.argv[5] || '8765';
fs.mkdirSync(out, { recursive: true });
var srv = cp.spawn(process.execPath, [path.join(site, 'serve_hold.js'), site, port], { stdio: 'ignore' }), prof = path.join(out, 'profile');
function chromeRun(args, tag) { var r = cp.spawnSync(chrome, ['--headless=new', '--disable-gpu', '--no-sandbox', '--user-data-dir=' + prof].concat(args), { timeout: 170000, encoding: 'utf8', maxBuffer: 64 * 1024 * 1024 }); return r; }
setTimeout(function () {
  var base = 'http://127.0.0.1:' + port + '/', r = chromeRun(['--virtual-time-budget=90000', '--dump-dom', base + 'driver_word.html'], 'driver');
  fs.writeFileSync(path.join(out, 'dump.html'), r.stdout || ''); console.log('driver chrome status=' + r.status + ' bytes=' + (r.stdout || '').length);
  chromeRun(['--window-size=1200,2600', '--virtual-time-budget=12000', '--screenshot=' + path.join(out, 'arena_step7.png'), base + 'arena.html#step=7'], 'arena');
  chromeRun(['--window-size=1200,2600', '--virtual-time-budget=12000', '--screenshot=' + path.join(out, 'ranch.png'), base + 'ranch.html'], 'ranch');
  srv.kill(); console.log('done');
}, 1500);
