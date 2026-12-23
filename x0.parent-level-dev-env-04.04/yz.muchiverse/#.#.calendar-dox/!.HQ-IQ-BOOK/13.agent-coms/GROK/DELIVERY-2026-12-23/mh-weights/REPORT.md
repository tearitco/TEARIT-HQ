# WRITTEN-BY: grok 2026-12-23. MakeHuman skin weights and bone roles.

## Job 1. RAN on debil, scratch ~/mh-weights-scratch

URL (RAN, HTTP 200): https://github.com/makehumancommunity/makehuman/raw/master/makehuman/data/rigs/default_weights.mhw
Size (RAN, wc): 897521 bytes
sha256 (RAN): 0f3641d651ae3d00ad6b4ccee43142edb109d3bd909d27d9e4139ef1beed8625
Licence on the file itself (READ): "license": "CC0". Copyright line (READ): (c) 2021 Data Collection AB, Joel Palmius, Jonas Hauquier.
Repo licence (READ, makehuman/license.txt section C): "These assets have been released under CC0 1.0 Universal." Section B says the source code is AGPL. This weights file is data, and its own field says CC0. Copy into the private delivery: yes. The bytes are default_weights.mhw beside this report.

default.json fetched fresh (RAN): https://raw.githubusercontent.com/makehuman-js/makehuman-data/master/src/json/rigs/default.json
sha256 (RAN): 5ae9d2ca155bdfa590afee37d2fdc6e87185a3cbff5521493a4664097cb34c51
That JSON's own license field (READ) says GNU Affero General Public License 3. Its weights_file field (READ) is default_weights.mhw. Bone count (RAN, jq keys): 163.

Fit (RAN, jq then awk on the pair list, 57107 pairs):
- Bones named in the weights file: 139.
- Bones in default.json with no weight list (24): levator02.L levator02.R levator03.L levator03.R levator04.L levator04.R oculi02.L oculi02.R oris02 oris04.L oris04.R oris06 oris06.L oris06.R risorius02.L risorius02.R special01 special03 special06.L special06.R temporalis01.L temporalis01.R temporalis02.L temporalis02.R. No extra weight names. No empty arrays.
- Highest vertex index: 19157. Lowest: 0. Every index from 0 through 19157 appears once in the sense that all 19158 indices have at least one weight. The 13380 body cap is below this max, so the file also covers helper vertices 13380 through 19157.
- Per-vertex sum, weights converted to thousandths (the file prints 3 decimals). Body vertices 0 to 13379: 13164 sum to 999, 1000 or 1001; 0 are zero; 216 are outside that band (examples 135 sums to 998, 541 sums to 1014, 559 sums to 1023). Helper vertices 13380 to 19157: 3021 inside 999 to 1001, 0 zero, 2757 outside. A strict float test of abs(sum-1) <= 0.001 under-counts because 3-decimal weights do not add to a clean binary 1.

## Job 2. RAN

makehuman_role_map.pdl. Judge (RAN): role_map PASS rows=163 expected_bones=163 dup=0 missing=0 extra=0 bad_L=0 bad_R=0 bad_role=0. counts torso=21 head=56 arm_l=24 arm_r=24 leg_l=19 leg_r=19.

Judgement calls (assigned, Claude can move them): clavicle, shoulder01, pelvis, spine01 to spine05, breast, root and special01, special03, special04, special05, special06 are torso. finger1-1, finger1-2 and finger1-3 (thumb) follow the .L or .R suffix onto arm_l or arm_r.

Pivots (READ, default.json joints). Most of these are 8-index lists. root is one index.
- arm_l upperarm01.L____head: 14046, 14047, 14048, 14049, 14050, 14051, 14052, 14053
- arm_r upperarm01.R____head: 14486, 14487, 14488, 14489, 14490, 14491, 14492, 14493
- leg_l upperleg01.L____head: 13846, 13847, 13848, 13849, 13850, 13851, 13852, 13853
- leg_r upperleg01.R____head: 14286, 14287, 14288, 14289, 14290, 14291, 14292, 14293
- head neck01____head: 14534, 14535, 14536, 14537, 14538, 14539, 14540, 14541
- torso root____head: 4223

NOT-PROVEN: I did not open a mesh and count its vertices. 13380 and the helper split are the task's number plus the index range in this file. I did not apply a pose.
