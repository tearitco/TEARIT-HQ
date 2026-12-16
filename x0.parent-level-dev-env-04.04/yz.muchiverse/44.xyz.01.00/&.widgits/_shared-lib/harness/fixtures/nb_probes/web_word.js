/* web_word probe (2026-12-08): the TEACH verb, the hangman WORD DUEL and the word Elo of chain.js (D230, D231). Every expected number below was worked out BY HAND on paper before the code ran (see the comment above each check). */
(function(){ var pass=0,total=0,T=TearChain,W=T.WORD;
 function check(n,got,want){ total++; if(String(got)===String(want)){pass++;console.log('WORD_OK '+n);} else console.log('WORD_FAIL '+n+' got=['+got+'] want=['+want+']'); }
 /* a seed whose voice is 2 (the careful voice: it tries to solve only when 70 percent of the letters show) */
 function voice(seed,name){ return parseInt(T.sha256(seed+'|'+name+'|voice').substr(0,2),16)%3; }
 function seedFor(name,v){ for(var i=0;i<200;i++){ if(voice('s'+i,name)===v) return 's'+i; } return 'none'; }
 var sa=seedFor('A',2), sb=seedFor('B',2);
 check('voice-seeds-found', sa!=='none'&&sb!=='none', 'true');
 /* HAND, phrase "tea eat" (letters t e a, six in all), both careful (solve at 70), equal Elo.
    A knows tea and eat (weight 10 each). Turn 0, A: no letter shown, so no solve; every letter of both words scores 20; ties go to the frequency order e t a, so A guesses e: it is in both words, 2 points.
    Turn 1, B (knows nothing): frequency order, e is shown, so t: 2 points. 4 of 6 letters shown = 66 percent, under 70, so nobody solves.
    Turn 2, A: te_ and e_t both fit a known word and only a is missing: a, 2 points, all six letters shown, so A completes the phrase and wins with 4 points to 2, nobody lost a life. Three log rows. */
 var A={name:'A',seed:sa,snap:{tea:10,eat:10}}, B={name:'B',seed:sb,snap:{}};
 var r=T.duel('tea eat',A,B,'m1');
 check('hand-winner-A', r.winner, 0);
 check('hand-points-4-2', r.pts.join('-'), '4-2');
 check('hand-lives-6-6', r.lives.join('-'), '6-6');
 check('hand-three-turns', r.log.length, 3);
 check('hand-guess-order-e-t-a', r.log.map(function(l){return l.letter;}).join(''), 'eta');
 check('hand-words-that-helped', Object.keys(r.hits[0]).sort().join(','), 'eat,tea');
 /* HAND, the same phrase with the two pets swapped in seat only: A (no words) moves first and guesses e; B (words) moves second and guesses t (t and a tie at 20, t comes first in the frequency order); then A (no words) guesses a and COMPLETES the phrase. So knowing words does not win by itself: moving first matters, and the doc says so. */
 var r2=T.duel('tea eat',{name:'A',seed:sa,snap:{}},{name:'B',seed:sb,snap:{tea:10,eat:10}},'m1');
 check('hand-seat-effect-winner-A', r2.winner, 0);
 check('hand-seat-effect-points-4-2', r2.pts.join('-'), '4-2');
 /* HAND, the one-letter phrase "a", nobody knows any word: A guesses e (wrong, 5 lives), B guesses t (wrong, 5 lives), A guesses a (right) and completes it on turn 2: winner A, three log rows, lives 5-5. */
 var r3=T.duel('a',{name:'A',seed:sa,snap:{}},{name:'B',seed:sb,snap:{}},'m2');
 check('hand-one-letter-phrase', r3.winner+'/'+r3.log.length+'/'+r3.lives.join('-'), '0/3/5-5');
 /* HAND, the same duel twice gives the same bytes (replay) */
 check('replay-same-bytes', JSON.stringify(T.duel('tea eat',A,B,'m1')), JSON.stringify(r));
 /* HAND, Elo with K 32: equal ratings, the winner gains floor((32*500+500)/1000)=16; 1200 beats 1000: E 760, floor((32*240+500)/1000)=8; 1000 beats 1200: floor((32*760+500)/1000)=24 */
 check('elo-equal-16', T.eloGain(1000,1000), 16);
 check('elo-favourite-8', T.eloGain(1200,1000), 8);
 check('elo-upset-24', T.eloGain(1000,1200), 24);
 /* the bank */
 check('bank-has-45-phrases', T.BANK.length, 45);
 T.BANK.forEach(function(b){ console.log('BANKROW '+b.replace('|',' ')); });
 /* the chain: a real mined chain, hand-known coin arithmetic. TEACH costs 5 coins each (RULE teachCost), paid to the house pool. */
 var cfg={zeros:1}, ch='', ts=1000;
 function add(rows){ var m=T.mine(ch,'minr',rows,ts++,cfg); if(!m.ok) return {ok:false,error:'mine '+(m.error||'')}; var t=ch+m.line+'\n', v=T.verify(t,cfg); if(v.ok) ch=t; return v; }
 add([]); add(['FAUCET|ann|1000|1','FAUCET|bob|1000|2']);
 add(['PET|rex|alpha beta|ann|3','PET|tia|gamma delta|bob|4','FAUCET|rex|500|5','FAUCET|tia|500|6']);
 var v=add(['TEACH|rex|light|ann|7','TEACH|rex|lord|ann|7']);
 check('teach-two-words-cost-10', v.ok+' '+v.balances.rex+' '+Object.keys(v.pets.rex.words).sort().join(','), 'true 490 light,lord');
 check('teach-weight-starts-10', v.pets.rex.words.light, 10);
 v=add(['TEACH|rex|light|ann|8']); check('teach-same-word-refused', v.ok+' '+v.error, 'false rex already knows light');
 v=add(['TEACH|rex|Lord1|ann|8']); check('teach-bad-word-refused', v.ok+' '+v.error, 'false a word is 2 to 12 letters, a to z');
 v=add(['TEACH|rex|grace|bob|8']); check('teach-not-your-pet-refused', v.ok+' '+v.error, 'false not the owner of rex');
 v=add(['TEACH|rex|grace|ann|8']); check('teach-then-state', v.ok+' '+v.balances.rex+' '+v.balances._ranch, 'true 485 15');
 v=add(['ARENA|d1|hang|ann|9']); check('arena-hang-opens', v.ok, 'true');
 v=add(['JOIN|d1|rex|ann|10','JOIN|d1|tia|bob|11']); check('both-join-pay-20-each', v.ok+' '+v.arenas.d1.pot, 'true 40');
 v=add(['TEACH|tia|mercy|bob|12']); check('teach-after-join-allowed', v.ok, 'true');
 v=add(['FIGHT|d1|ann|13']); check('fight-too-early-refused (JOINs in block 6, 6 plus the wait of 2 is 8)', v.ok+' '+v.error, 'false the phrase is chosen from block 8: fight in a later block');
 v=add(['FILL|d1|ann|13']); check('fill-refused-in-word-duel', v.ok+' '+v.error, 'false a word duel needs two real pets');
 add([]); add([]); add([]);
 v=add(['FIGHT|d1|ann|14']); check('fight-after-wait-ok', v.ok, 'true');
 var a=v.arenas.d1, d=a.duel;
 check('snapshot-ignores-later-teaching', Object.keys(a.members[1].snap).length+' '+('mercy' in a.members[1].snap), '0 false');
 check('snapshot-holds-three-words', Object.keys(a.members[0].snap).sort().join(','), 'grace,light,lord');
 check('winner-paid-net-pot-36', v.balances[a.winners[0]]-(a.winners[0]==='rex'?485-20:500-20-5), 36);
 check('elo-moved-16-and-sums-to-2000', (v.pets.rex.welo+v.pets.tia.welo)+' '+Math.abs(v.pets.rex.welo-1000), '2000 16');
 check('record-1-win-1-loss', v.pets.rex.wW+v.pets.rex.wL+v.pets.tia.wW+v.pets.tia.wL, 2);
 check('arena-closed-after-fight', a.open, false);
 var v2=T.verify(ch,cfg); check('replay-whole-chain-identical', JSON.stringify(v2.arenas.d1.duel)===JSON.stringify(d)&&v2.pets.rex.welo===v.pets.rex.welo, 'true');
 check('phrase-is-a-bank-row', T.BANK.map(function(b){return b.split('|')[1];}).indexOf(d.phrase)>=0, 'true');
 console.log('WORD_DONE'); console.log('WORD_TESTRESULT '+pass+'/'+total);
})();
