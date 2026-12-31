// The live room. The name is kept in this browser only (localStorage); lines are kept by the server in memory, not on disk.
var KEY = 'lan_room_name';
var ws = null;
function el(id) { return document.getElementById(id); }
function status(s) { el('status').textContent = s; }
function line(who, text) {
  var p = document.createElement('p');
  p.textContent = who ? who + ': ' + text : text;
  el('log').appendChild(p);
  while (el('log').childNodes.length > 30) el('log').removeChild(el('log').firstChild);
}
function join() {
  var name = el('name').value.trim();
  if (!name) { status('Type a name first.'); return; }
  localStorage.setItem(KEY, name);
  if (ws) ws.close();
  el('log').textContent = '';
  status('Connecting...');
  var s = new WebSocket('ws://' + location.host + '/room');
  ws = s;
  s.onopen = function () { s.send('N' + name); status('You are in as ' + name); };
  s.onmessage = function (e) {
    var kind = e.data.charAt(0), rest = e.data.slice(1);
    if (kind === 'M') { var tab = rest.indexOf('\t'); line(rest.slice(0, tab), rest.slice(tab + 1)); }
    else if (kind === 'J') line('', rest + ' came in');
    else if (kind === 'L') line('', rest + ' left');
    else if (kind === 'C') el('count').textContent = 'People here: ' + rest;
    else if (kind === 'E') status(rest);
  };
  s.onclose = function () { if (ws === s) { status('Not connected. Press Join to try again.'); el('count').textContent = 'People here: 0'; } };
}
function send() {
  var text = el('text').value.trim();
  if (!text) return;
  if (!ws || ws.readyState !== 1) { status('Join first.'); return; }
  ws.send('M' + text);
  el('text').value = '';
}
el('join').addEventListener('click', join);
el('send').addEventListener('click', send);
el('name').addEventListener('keydown', function (e) { if (e.key === 'Enter') join(); });
el('text').addEventListener('keydown', function (e) { if (e.key === 'Enter') send(); });
var saved = localStorage.getItem(KEY);
if (saved) { el('name').value = saved; join(); }
