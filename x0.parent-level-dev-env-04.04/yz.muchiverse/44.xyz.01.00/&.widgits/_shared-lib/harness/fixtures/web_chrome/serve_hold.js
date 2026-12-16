const http=require('http'),fs=require('fs'),path=require('path'),root=process.argv[2],port=+process.argv[3];let held=[];
http.createServer((q,s)=>{const u=decodeURIComponent(q.url.split('?')[0]);
 if(u==='/hold.js'){held.push(s);setTimeout(()=>{try{s.writeHead(200,{'content-type':'text/javascript'});s.end('')}catch(e){}},90000);return}
 if(u==='/done'){held.forEach(h=>{try{h.writeHead(200,{'content-type':'text/javascript'});h.end('')}catch(e){}});held=[];s.writeHead(200);s.end('ok');return}
 let p=path.join(root,u);if(p.endsWith('/'))p+='index.html';fs.readFile(p,(e,d)=>{if(e){s.writeHead(404);s.end('no');return}const t={'.html':'text/html','.js':'text/javascript','.css':'text/css','.png':'image/png','.jpg':'image/jpeg','.txt':'text/plain'}[path.extname(p)]||'application/octet-stream';s.writeHead(200,{'content-type':t});s.end(d)})}).listen(port,'127.0.0.1');
