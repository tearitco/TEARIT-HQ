/* web_chain_signed probe (2026-11-30): signed rows on the tearit web chain. Page = nacl-fast.js + chain.js. Keys are made from FIXED SEEDS (deterministic, test only).
 * LITERALS: CID is the chain id of the genesis SIGNING|1|harness-world mined at ts 1700000000 (zeros 2); SOP_SIG was produced by the house sig_op with the fixture key sig_test_key.pem (the case re-produces it
 * live, so it cannot drift); JSSIG is what this file's JS signs for the fixed seed 7 (the case verifies it with sig_op verify). */
(function(){ var pass=0,total=0,T=TearChain,cfg={zeros:2},ts=1700000000,nn=100;
 function check(n,got,want){ total++; if(got===want){pass++;console.log('WEBCHAIN_OK '+n);} else console.log('WEBCHAIN_FAIL '+n+' got=['+got+'] want=['+want+']'); }
 function hex(a){var s='',i;for(i=0;i<a.length;i++)s+=(a[i]<16?'0':'')+a[i].toString(16);return s;}
 function keyOf(seedByte){var sd=new Uint8Array(32),i;for(i=0;i<32;i++)sd[i]=seedByte;var k=nacl.sign.keyPair.fromSeed(sd);return {pub:hex(k.publicKey),sec:hex(k.secretKey)};}
 var CID='00e7d2d88829e284e9ed6709e859926e1027fe59e1c8b4cea6ac418defd80f79', FIXPUB='fde83f690ff40fc4a8e891ac18e0376e43a23c493dc8b0cbd829b5e0086fcf0a';
 var SOP_SIG='2321e899434be89547028b72c6765832b4587003f2f5a6f0421386a5e7a85941cb0f53ab6f2f97c72271c43905d48eeae1d1454c5834795c6b3fd319ad109e09';
 var JSSIG='3638380c2d21ecf83c9bddf7bf283a7c274ffdbf825131ee799c241c57c0c43606a96b7fe702cc715691938d8664ceced138268bb3e88c505e195d60437b2309';
 var g=T.mine('','tearit',['SIGNING|1|harness-world'],ts,cfg), chain=g.line+'\n';
 check('genesis-chain-id-literal',T.chainId(chain),CID); check('genesis-is-signed-policy',String(T.verify(chain,cfg).signed),'true');
 var A=keyOf(1),B=keyOf(2),M=keyOf(3), JS7=keyOf(7);
 function sub(text,key,inner){ts++;var row=T.signRow(key.sec,T.chainId(text),inner,String(nn++));return T.applyRows(text,'steward',[row],ts,cfg);}
 function add(key,inner){var r=sub(chain,key,inner);if(r.accepted.length)chain=r.text;return r;}
 /* two-direction literals against the house sig_op */
 check('js-signature-for-fixed-seed-is-the-literal',T.signRow(JS7.sec,CID,'MSG|alice|general|hello from the page|1700000003','79').split('|')[3],JSSIG);
 var kc=T.mine(chain,'steward',['SIGNED|'+FIXPUB+'|78|'+SOP_SIG+'|KEY|alice|'+FIXPUB+'|1700000002'],1700000002,cfg), kv=T.verify(chain+kc.line+'\n',cfg);
 check('sig_op-made-signature-accepted-by-chain.js',kv.ok+' '+(kv.keys&&kv.keys.alice===FIXPUB),'true true');
 var bad=SOP_SIG.charAt(0)==='0'?'1'+SOP_SIG.slice(1):'0'+SOP_SIG.slice(1), kb=T.mine(chain,'steward',['SIGNED|'+FIXPUB+'|78|'+bad+'|KEY|alice|'+FIXPUB+'|1700000002'],1700000002,cfg);
 check('CONTROL-flipped-sig_op-signature-refused',T.verify(chain+kb.line+'\n',cfg).error,'bad signature');
 /* names and the ownership attack of the bug report */
 check('alice-claims-name',add(A,'KEY|alice|'+A.pub+'|'+ts).accepted.length,1); check('bob-claims-name',add(B,'KEY|bob|'+B.pub+'|'+ts).accepted.length,1);
 check('mallory-cannot-claim-alice',sub(chain,M,'KEY|alice|'+M.pub+'|'+ts).rejected[0].why,'name already taken');
 check('key-row-must-be-signed-by-its-own-key',sub(chain,M,'KEY|carol|'+A.pub+'|'+ts).rejected[0].why,'a KEY row must be signed by the key it binds');
 check('alice-hatches',add(A,'PET|rex|red dragon words|alice|'+ts).accepted.length,1);
 check('pet-name-cannot-equal-a-claimed-name',sub(chain,A,'PET|bob|x words|alice|'+ts).rejected[0].why,'name already used');
 check('ATTACK-transfer-naming-alice-by-mallory-refused',sub(chain,M,'TRANSFER|rex|mallory|alice|'+ts).rejected[0].why,'the signer does not hold alice');
 check('ATTACK-bob-feeds-alices-pet-refused',sub(chain,B,'FEED|rex|bread|alice|'+ts).rejected[0].why,'the signer does not hold alice');
 check('alice-funds-and-feeds-her-pet',add(A,'FAUCET|alice|1000|'+ts).accepted.length+' '+add(A,'TX|alice|rex|200|'+ts+'|f0').accepted.length+' '+add(A,'FEED|rex|bread|alice|'+ts).accepted.length,'1 1 1');
 check('ATTACK-bob-spends-alices-coins-refused',sub(chain,B,'TX|alice|bob|500|'+ts+'|x1').rejected[0].why,'the signer does not hold alice');
 check('ATTACK-bob-spends-alices-pet-wallet-refused',sub(chain,B,'TX|rex|bob|1|'+ts+'|x3').rejected[0].why,'the signer does not hold rex');
 check('alice-sends-coins',add(A,'TX|alice|bob|300|'+ts+'|x2').accepted.length,1); check('bob-has-the-coins',String(T.verify(chain,cfg).balances.bob),'300');
 /* raw rows: unsigned, replayed, tampered, other chain, garbage */
 var raw=T.mine(chain,'steward',['FEED|rex|bread|alice|'+ts],ts,cfg); check('unsigned-row-refused-on-signed-chain',T.verify(chain+raw.line+'\n',cfg).error,'unsigned row on a signed chain');
 var row=T.signRow(A.sec,T.chainId(chain),'MSG|alice|general|hi|'+ts,'900'), m1=T.mine(chain,'steward',[row],ts,cfg), c2=chain+m1.line+'\n'; check('signed-message-accepted',String(T.verify(c2,cfg).ok),'true');
 var m2=T.mine(c2,'steward',[row],ts+1,cfg); check('replayed-nonce-refused',T.verify(c2+m2.line+'\n',cfg).error,'nonce already used');
 var m3=T.mine(chain,'steward',[row.replace('|hi|','|ho|')],ts,cfg); check('tampered-text-refused',T.verify(chain+m3.line+'\n',cfg).error,'bad signature');
 var other=T.mine('','tearit',['SIGNING|1|other-world'],ts,cfg).line+'\n', m4=T.mine(chain,'steward',[T.signRow(A.sec,T.chainId(other),'MSG|alice|general|hi|'+ts,'901')],ts,cfg);
 check('other-world-signature-refused',T.verify(chain+m4.line+'\n',cfg).error,'bad signature');
 var m5=T.mine(chain,'steward',['SIGNED|'+A.pub+'|950|'+new Array(65).join('00')+'|MSG|alice|general|x|'+ts],ts,cfg); check('zero-signature-refused',T.verify(chain+m5.line+'\n',cfg).error,'bad signature');
 check('signing-row-only-first-row-of-block-0',T.verify(chain+T.mine(chain,'steward',['SIGNING|1|again-again'],ts,cfg).line+'\n',cfg).error,'SIGNING is only the first row of block 0, as SIGNING|1|<world salt>');
 /* the takeover by upload */
 var junk=T.mine('','mallory',['SIGNING|1|mallory-world'],ts,cfg).line+'\n',i; for(i=0;i<5;i++)junk+=T.mine(junk,'mallory',[],ts+10+i,cfg).line+'\n';
 var mg=T.merge(chain,junk,cfg); check('stranger-signed-chain-cannot-replace-yours',mg.winner+' '+mg.reason,'a b rejected: a different world (other block 0)');
 var lg=T.mine('','mallory',[],ts,cfg).line+'\n'; for(i=0;i<5;i++)lg+=T.mine(lg,'mallory',[],ts+10+i,cfg).line+'\n';
 var mg2=T.merge(chain,lg,cfg); check('unsigned-chain-cannot-replace-signed',mg2.winner+' '+mg2.reason,'a b rejected: an unsigned chain can never replace a signed one');
 check('rex-still-alices-after-both-merges',T.verify(mg2.text,cfg).pets.rex.owner,'alice'); check('empty-visitor-takes-the-signed-chain',T.merge('',chain,cfg).winner,'b'); check('legacy-save-yields-to-signed',T.merge(lg,chain,cfg).winner,'b');
 check('legacy-chain-refuses-signed-rows',T.verify(lg+T.mine(lg,'steward',[row],ts,cfg).line+'\n',cfg).error,'signing is not enabled on this chain');
 console.log('WEBCHAIN_TESTDONE'); console.log('WEBCHAIN_TESTRESULT '+pass+'/'+total);
})();
