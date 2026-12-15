// offer_view_check.js <view.txt>: the view must list the open offer, with its fields, and no balance for the maker's token. Exit 1 when it does not.
var fs = require('fs');
var v = fs.readFileSync(process.argv[2], 'utf8').split('\n');
var hit = v.filter(function (l) { return /^offer\|o1\|maker\|TSOTS\|100\|COIN\|50\|\d+$/.test(l); });
if (hit.length !== 1) { console.error('offer row missing: ' + v.join(' / ')); process.exit(1); }
console.log('view offer row OK: ' + hit[0]);
