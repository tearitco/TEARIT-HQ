// node design/selftest-node.js  -- runs the engine self-tests extracted from docs/index.html
const fs=require('fs'),path=require('path');
const h=fs.readFileSync(path.join(__dirname,'..','docs','index.html'),'utf8');
const src=h.split('<script id="engine">')[1].split('</script>')[0];
const m={exports:{}};new Function('module',src)(m);
let bad=0;m.exports.selfTests().forEach(t=>{if(!t.pass)bad++;console.log((t.pass?'PASS':'FAIL'),t.name,'|',t.detail);});
console.log(bad?bad+' FAILED':'all passed');process.exit(bad?1:0);
