# NB DOM/URL Blockers — Scoped Design

**Date:** 2026-11-28  
**Branch:** `opencode` (local, unpushed)  
**Latest verified commit in this trail:** `eafc36522` (`HTMLCollection-supported-property-names` 4/6 -> 5/6)  
**Status:** Design draft; no behavior change implied by this document.  
**Scope:** Network browser DOM/URL/WPT blockers that need explicit model decisions before more ad-hoc fixes.

## Reading guide

For each blocker: **Outline -> Current state -> Constraints -> Options -> Recommended design -> Migration plan -> Risks -> Acceptance/tests -> Motivation**.

Evidence is grounded in current source files:
- `x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00/&.hq-apps/network/nb_dom.h`
- `.../&.hq-apps/network/ops/nb_worker_attr_ns.c`
- `.../&.hq-apps/network/ops/nb_worker_attributes.c`
- `.../&.hq-apps/network/ops/nb_worker_collections.c`
- `.../&.hq-apps/network/ops/nb_worker_install_list_classes.c`
- `.../&.hq-apps/network/ops/nb_worker_selector_*.c`
- `.../&.hq-apps/network/ops/nb_worker_url_*.c`, `nb_worker_anchor_url.c`

Verification baseline: last full `setsid bash tests/nb_all_tests.sh` green at `c33f09dee` (`RC=0`), not rerun since. WPT evidence uses NB page.state `Found/Pass/Fail` / `WPTLOG`, with env-noise classified separately.

---

## Blocker 1 — NS Attr / NamedNodeMap / Attr Identity

### Outline
- **Problem:** Attributes are modeled as a flat C-string blob plus a separate `ns_attrs` blob. This cannot represent full DOM attr semantics: same qualified name in different namespaces, stable Attr node identity, live Attr.value, ordered NamedNodeMap, ownerElement/adoption behavior.
- **Impact:** `Element-setAttribute` 1/2, `Element-removeAttribute` 0/2, `Element-setAttributeNodeNS` 0/3, `Document-adoptNode` 20/25, `Document-getElementById` 17/18 (Attr.value liveness), `Node-baseURI` 5/9 attr-related cases.
- **Classification:** deep model change; do not patch opportunistically.

### Current state
- `NbNode` (`nb_dom.h`) has `id`, `cls`, `attrs` (raw attr blob), `ns`, `local_name`, `qname`, `ns_attrs` (`ns\x1fqname\x1fvalue\x1e...`).
- `nb_worker_attributes.c` builds a fresh JS NamedNodeMap-like array on every `element.attributes` access, with synthesized `Attr` objects and `getNamedItem*`/`setNamedItem*`/`removeNamedItem*`/`item`. No stable identity.
- `nb_worker_attr_ns.c` adds minimal NS get/set/remove/has by scanning `ns_attrs`; set also updates the flat blob. `getAttributeNS` null-namespace path scans flat attrs by local name.
- Flat blob helpers (`attrs_set`, `nb_attr_get`, `nb_attr_has`) are qname-oriented and C-string oriented. They cannot represent two attrs with same qname and different namespace URIs.
- Serialization (`nb_serialize`/`nb_dom_load`) has no explicit attr-record format beyond existing blobs; any wire change must be versioned/backward compatible.

### Constraints
- **Wire compatibility:** fetch.dom is written by manager, read by worker. Format changes need versioning and old-reader tolerance, or a coordinated bump.
- **Hot paths:** selector attribute matching, getAttribute/setAttribute, serialization, clone/isEqualNode. Do not make every attr access allocate heavily.
- **Identity semantics:** Attr nodes are same object while attached as the same attribute; replacing/removing can change identity as spec requires.
- **C-string NUL:** current blobs are NUL-terminated; raw NUL in attr values is a separate but related storage problem (Blocker 3).
- **Incremental safety:** many DOM tests are already green; migrate behind helpers.

### Options

| Option | Summary | Pros | Cons | Verdict |
|---|---|---|---|---|
| A. Patch flat blob | Encode namespace disambiguation into flat blob | Small initial diff | Unmaintainable, no Attr identity/liveness | No |
| B. Dual model | Keep flat blob canonical for HTML null-namespace, ns_attrs for namespaced | Limited blast radius | Sync bugs; same-qname-different-ns still awkward; no identity | No long term |
| C. Canonical NbAttr records | Ordered attr records in NbNode; legacy blobs become caches/compat serialization | Correct foundation; supports identity, ordering, NS | Larger refactor; needs careful migration | **Recommended** |
| D. JS-only Attr layer | Keep C blobs, model Attr objects in JS side tables | Fast to prototype | C/JS split-brain; selector/serialize/clone/equality diverge | No |

### Recommended design (Option C, phased)

#### 1) Canonical data model

Add a small C record:

```c
typedef struct NbAttr {
    char *ns;        /* NULL for null namespace */
    char *prefix;    /* NULL if none */
    char *local;     /* localName, required */
    char *qname;     /* qualified name, required */
    char *value;     /* bytes; see NUL policy */
    size_t value_len;
    uint32_t flags;  /* NB_ATTR_HTML, NB_ATTR_XMLNS, NB_ATTR_ID, NB_ATTR_CLASS */
} NbAttr;
```

NbNode gains:

```c
NbAttr *attrv;
uint16_t attr_len;
uint16_t attr_cap;
unsigned attr_dirty_blob:1; /* flat attrs cache invalid */
unsigned attr_dirty_ns:1;   /* ns_attrs cache invalid */
```

During migration, keep `char *attrs` and `char *ns_attrs` as derived caches. New code reads/writes `attrv`; old read-only call sites can use lazily regenerated blobs until converted.

#### 2) Attribute invariants

- Uniqueness key is `(namespace, localName)` where namespace is null or URI string.
- `setAttribute(name, value)` on HTML element in HTML document: ASCII-lowercase `name`, then set as null-namespace attribute.
- `setAttributeNS(ns, qname, value)` validates qname/ns rules; updates existing by `(ns, localName)`.
- `removeAttribute(name)` removes by qualified-name match, ASCII case-insensitive in HTML namespace, case-sensitive otherwise as current behavior requires; document carefully.
- `getAttributeNS(ns, local)` is case-sensitive on localName.
- Order is insertion order, except replacements keep existing position.

#### 3) JS Attr / NamedNodeMap model

- `element.attributes` returns a live NamedNodeMap wrapper. It must observe mutations.
- Attr JS objects are identity-stable per attached attribute record. Store a weak-ish mapping keyed by `(NbNode*, attr_slot_id)` or give each NbAttr a stable generation/id. Avoid dangling pointers on compaction.
- `Attr.value` setter mutates NbNode attr record and invalidates caches; also sync `id`/`cls` fast fields.
- `ownerElement` returns element while attached, null when detached.
- `NamedNodeMap` supports index, named by qname, `getNamedItem`, `getNamedItemNS`, `setNamedItem`, `setNamedItemNS`, `removeNamedItem`, `removeNamedItemNS`, `item`, `length`.

#### 4) API layer

Introduce internal helpers and migrate call sites:

```c
NbAttr *nb_attr_find_qname(NbNode *n, const char *qname, int html_ci);
NbAttr *nb_attr_find_ns(NbNode *n, const char *ns, const char *local);
const char *nb_attr_get_qname(NbNode *n, const char *qname);
int nb_attr_set_qname(NbNode *n, const char *qname, const char *value, size_t len);
int nb_attr_set_ns(NbNode *n, const char *ns, const char *qname, const char *value, size_t len);
int nb_attr_remove_qname(NbNode *n, const char *qname, int html_ci);
int nb_attr_remove_ns(NbNode *n, const char *ns, const char *local);
void nb_attr_invalidate_caches(NbNode *n);
const char *nb_attr_flat_blob(NbNode *n); /* lazy compat */
```

### Migration plan

1. **Inventory** all attr blob call sites (`rg '->attrs|ns_attrs|attrs_set|nb_attr_get|nb_attr_has|nb_el_attributes'`).
2. **Add NbAttr vector** to NbNode; parser populates it; `nb_node_free` frees it. Keep old fields populated.
3. **Route set/get/remove through new helpers** for JS DOM methods first. Keep selector/serialization on compat blob initially.
4. **Fix same-qname different-namespace** by making canonical records authoritative; compat flat blob can only represent one qname - mark it lossy or generate namespaced debug form and update readers.
5. **Implement stable Attr objects** for `getAttributeNode*`; then `setAttributeNode*`/`removeAttributeNode*`.
6. **Live NamedNodeMap**: move from snapshot array to wrapper/proxy backed by NbNode attr vector.
7. **Serialization version bump**: add format marker/version in fetch.dom; loader accepts old format.
8. **Remove compat blob dependence** after all readers migrated and perf measured.

### Risks
- **Serialization breakage** between manager/worker if not versioned.
- **Selector regressions** if attr matching changes case/ns behavior.
- **Memory/GC pressure** from stable Attr wrappers.
- **Compaction/slot reuse bugs** causing stale Attr identity; use stable attr IDs.

### Acceptance/tests
- `Element-removeAttribute.html` 0/2 -> 2/2.
- `Element-setAttribute.html` 1/2 -> 2/2.
- `Element-setAttributeNodeNS.html` 0/3 -> measurable gain, target 3/3.
- `Document-adoptNode.html` attr-related remaining cases improve.
- `Document-getElementById.html` Attr.value liveness case improves.
- No regressions: `Node-isEqualNode` 9/9, `Element-getElementsByTagName*`, selector attr tests, `nb_all_tests.sh`.

### Motivation
This blocker is the largest semantic debt cluster. It blocks many WPT files by model, not by missing if-statements. A correct attr record model makes NS, identity, liveness, NamedNodeMap, adoption, cloning, and equality coherent.

---

## Blocker 2 — Live Collection / Platform-Object Exotica

### Outline
- **Problem:** Collections are implemented with JS Proxy + ad hoc refresh. This covers common cases but not full platform-object invariants, NodeList liveness, or supported property semantics.
- **Impact:** `Node-childNodes` 1/6, `HTMLCollection-supported-property-names` 5/6, supported-property-indices/own-props gaps, potential exotic ownKeys/defineProperty invariant failures.
- **Classification:** split into safe near-term proxy gains and a later class/exotic design.

### Current state
- `nb_worker_collections.c` defines Proxy traps: get, set, deleteProperty, defineProperty, getOwnPropertyDescriptor, has, ownKeys.
- Refresh is triggered on `length`, `item`, numeric index get; `__nb_live_refresh`/`__nb_live_refreshing` guard reentrancy.
- Named properties are exposed as own properties; guards reject set/define/delete on node-valued named props and indexed props.
- `children` is a live HTMLCollection; `childNodes` remains legacy array (NodeList liveness gap).
- `HTMLCollection-supported-property-names` remaining failure: "Trying to set an expando that shadows a named property that gets added later" — needs careful handling of future named properties and expando/configurability rules.

### Constraints
- **Proxy invariants:** non-configurable properties reported by getOwnPropertyDescriptor must appear in ownKeys; cannot report incompatible descriptors.
- **Performance:** collection access is common in DOM-heavy pages/WPT.
- **Mutation invalidation:** live collections must observe DOM mutations; current design refreshes lazily.
- **Static vs live:** `querySelectorAll` NodeList static; `childNodes`, `getElementsBy*`, `children` live.

### Options

| Option | Summary | Pros | Cons | Verdict |
|---|---|---|---|---|
| A. Extend Proxy | Case-by-case trap fixes | Fast measurable gains | Invariant edge cases accumulate | **Phase 1** |
| B. C-backed exotic class | QuickJS class/exotic handlers with collection state | Cleaner invariants | More plumbing; larger change | Phase 2 if needed |
| C. Hybrid | Proxy now, class-backed when invariants block | Pragmatic | Temporary duplication | **Recommended** |

### Recommended design

#### Phase 2A — complete Proxy semantics safely

1. **Supported named properties registry**: during refresh, record supported named ids/names in an internal hidden structure, not by heuristic "value is node". This allows correct handling when a named prop is removed/added later.
2. **Expando shadowing later-added named property**: per spec/platform object behavior, this is subtle. Implement by checking whether property is a supported property name at define time; if user-defined data property exists and later collection supports same name, behavior depends on WebIDL legacy platform object rules. Add targeted probe before coding.
3. **ownKeys order**: indices ascending, then supported named properties in DOM order of first element with that name (per spec), then own string keys, then symbols. Ensure no duplicates.
4. **getOwnPropertyDescriptor**: indexed and supported named properties should be enumerable/configurable as required by HTMLCollection/legacy platform object; verify WPT expectations.
5. **childNodes liveness**: convert Node.childNodes to live NodeList with same refresh mechanism, but NodeList proto differences (`forEach` present) and no namedItem.
6. **Static NodeList**: querySelectorAll remains static snapshot.

#### Phase 2B — class/exotic migration

If Proxy invariants block progress:
- Create `NbCollection` C struct: `{kind, root, filter_tag/ns/class, cached_nodes, cached_len, dirty_gen, named_map}`.
- Wrap as QuickJS class object with custom `get_own_property`, `get_property`, `define_own_property`, `delete_property`, `get_own_property_names`.
- Mutation hooks mark `dirty_gen`.

### Migration plan
1. Probe `HTMLCollection-supported-property-indices.html`, `HTMLCollection-own-props.html`, `Node-childNodes.html` and classify failures.
2. Replace node-valued heuristic with explicit supported-named-property tracking.
3. Fix supported-property-names remaining case with narrow test-first change.
4. Implement live childNodes NodeList; audit all code assuming childNodes is plain array.
5. Add mutation invalidation points: insert/remove/replaceChildren/adopt/rename id/name/class.
6. Re-run collection WPT cluster and nb_all_tests.

### Risks
- Proxy invariant TypeErrors become runtime crashes.
- Live childNodes changes can break existing code that used array methods/assumptions.
- Refresh during iteration/mutation can cause observable order issues.

### Acceptance/tests
- `HTMLCollection-supported-property-names.html` 5/6 -> 6/6.
- `HTMLCollection-supported-property-indices.html` and `HTMLCollection-own-props.html` measurable gains.
- `Node-childNodes.html` 1/6 improves.
- No regressions in existing collection suites and ParentNode/ChildNode tests.

### Motivation
Collections are a multiplier: one correct model fixes many DOM APIs. The Proxy has already delivered wins; the next gains require explicit invariants rather than more ad hoc guards.

---

## Blocker 3 — URL Raw NUL / C-string Storage

### Outline
- **Problem:** Raw NUL bytes cannot roundtrip through C-string attr/URL storage. URL WPT has 5 remaining failures, 3 of them raw-NUL related.
- **Impact:** `url/url-constructor.any.html` / `url-a-element` equivalent 892/897; 3 raw-NUL failure-href roundtrips, 1 trailing-space clean_input roundtrip, 1 `#` base-null diag5 harness artifact.
- **Classification:** small count, but requires explicit storage contract.

### Current state
- `JS_ToCStringLen`/`JS_NewStringLen` are used in some DOM paths; NbNode text supports `text_len`.
- Attr storage (`NbNode.attrs`, `ns_attrs`, `nb_node_set_attr_raw`) is NUL-terminated C strings.
- `setAttribute` encodes NUL as `%00` for storage - good for avoiding truncation, but changes observed value/roundtrip semantics.
- `nb_url_clean_input` trims C0/space; must preserve `%00`-encoded sequences as data.

### Constraints
- Raw NUL in C strings truncates at first `\0`; all strcmp/strlen/strdup users become unsafe.
- URL spec and WPTs have precise expectations; "close enough" is not acceptable.
- Must not regress 892 passing URL cases.

### Options

| Option | Summary | Pros | Cons | Verdict |
|---|---|---|---|---|
| A. Document limitation | Keep C strings, accept raw NUL failures | Zero risk now | Leaves known incompatibility | Temporary only |
| B. Length-aware values in NbAttr | Store value bytes + length in canonical attr records | Correct, aligns with Blocker 1 | Requires Blocker 1 refactor | **Recommended long term** |
| C. URL-only sidecar | Store raw href bytes in special field | Narrow fix | Duplicate truth, ugly | Avoid unless urgent |

### Recommended design

#### Near-term (before Blocker 1)
- Fix the 2 non-NUL URL failures first: trailing-space clean_input roundtrip and `#` base-null diag5 harness artifact. These are likely parser/harness issues, not storage.
- For raw NUL, keep an explicit compatibility note in tests/design; do not fake pass.

#### Long-term (with Blocker 1)
- `NbAttr.value_len` stores true byte length; value bytes may include NUL.
- JS boundary: use `JS_ToCStringLen` for input, `JS_NewStringLen` for output.
- C APIs that still need C strings get a lossy view only at explicit legacy boundaries; DOM getters should use length-aware paths.
- Serialization format must encode length-prefixed attr values (already true for text; extend to attrs).

### Migration plan
1. Re-run/inspect the 5 failing URL cases individually; capture exact assertion.
2. Fix trailing-space clean_input roundtrip - likely `nb_url_clean_input`/href setter serialization path.
3. Fix diag5 base-null `#` harness artifact - confirm whether it is NB harness or URL impl.
4. Land NbAttr length-aware values with Blocker 1; update attr get/set/serialize/clone/equality.
5. Re-test URL a-element target 897/897 or document remaining spec-level incompatibilities.

### Risks
- Length-aware values touch many string helpers; easy to introduce truncation bugs.
- URL parser may already assume C strings internally.

### Acceptance/tests
- 892/897 -> 894/897 after non-NUL fixes.
- 894/897 -> 897/897 only after length-aware storage, with no regressions.

### Motivation
The URL gap is small and measurable. Fixing the easy two first gives momentum; solving raw NUL properly requires the attr storage contract, not another percent-encoding hack.

---

## Blocker 4 — Realm / iframe / WPT Harness Environment

### Outline
- **Problem:** A significant portion of remaining WPT failures are environment/harness artifacts: missing iframe/realm, missing testharness status plumbing, navigation constraints.
- **Impact:** Node-removeChild 9 frame env errors, Node-isConnected iframe case, Comment/Text constructors 15/16 likely realm, many "cannot read property..." / "cannot set property 'status' of undefined".
- **Classification:** measurement and selective runtime capability, not bulk DOM patching.

### Current state
- NB runs WPT by loading test files in the browser worker environment. Some tests expect multi-window/iframe realms and standard WPT server behavior.
- page.state and console logs can be polluted by concurrent activity; manual eval and WPTLOG are more reliable.
- Env-noise is often mixed into semantic failures, obscuring real gaps.

### Constraints
- Full iframe/realm implementation is expensive and risky.
- False green is worse than honest env classification.
- Some tests also have genuine semantic dependencies under env failures.

### Options

| Option | Summary | Pros | Cons | Verdict |
|---|---|---|---|---|
| A. Triage manifest | Classify env-blocked tests with evidence | Cheap, improves focus | No WPT score gain | **Do now** |
| B. Minimal iframe shim | Implement targeted iframe/document/contentWindow/contentDocument | Unlocks selected clusters | Partial semantics can mislead | Selectively |
| C. External harness adapter | Run some WPTs in dedicated harness/runtime | Better signal | Integration/maintenance cost | Evaluate later |

### Recommended design

#### 4A — env-noise manifest (immediate)
Create a maintained manifest (doc section or JSON/MD table) with:
- test path
- observed failure
- classification: `semantic`, `env-iframe`, `env-realm`, `env-harness`, `hang`, `flaky`
- first failing assertion
- unblock dependency

#### 4B — minimal iframe capability (targeted)
Only after manifest identifies high-ROI cluster:
- `HTMLIFrameElement.contentDocument`, `contentWindow` for same-origin blank/srcdoc-ish cases.
- Document creation with separate realm/global object only where tests require it; otherwise same-realm document may be enough - be explicit.
- Hook into WPT testharness `add_result_callback`/status fields where NB environment breaks.

### Migration plan
1. Build manifest for top 30 failing/hanging DOM tests touched recently.
2. Separate semantic subtests from env errors in reporting.
3. Pick one cluster with clear ROI (e.g. removeChild frame-created nodes) and implement minimal support.
4. Re-run cluster; promote tests out of env-noise only with evidence.

### Risks
- Partial realm support creates subtle cross-global bugs.
- Harness adapters can diverge from NB runtime behavior.

### Acceptance/tests
- Env-noise manifest exists and is used in reports.
- Selected env-blocked tests move to semantic pass/fail with reproducible runs.
- No false-green claims.

### Motivation
Measurement quality is a feature. Without env classification, engineering time goes to phantom bugs.

---

## Blocker 5 — Form Validation Pseudos / Form State

### Outline
- **Problem:** Selector pseudos for form validity are missing.
- **Impact:** `Element-closest` 27/29 remaining 2 are `:invalid`; likely affects other selector tests.
- **Classification:** contained, high-ROI, should be done after confirming form state basics.

### Current state
- Selector matching supports `:scope`, `:empty`, child positional pseudos, `:not()` complex selectors.
- `:invalid`/`:valid`/`:required`/`:optional`/`:disabled`/`:enabled` support is incomplete or absent in compound matching.
- Form-associated element constraint validation in NB DOM is likely minimal.

### Constraints
- Full HTML constraint validation is large; avoid claiming full support.
- Need to be careful with disabled/hidden inputs, fieldsets, form owners, and novelty constraints.

### Options

| Option | Summary | Pros | Cons | Verdict |
|---|---|---|---|---|
| A. Selector stub | Hardcode `:invalid` for simple cases | Fast | Incorrect | No |
| B. Minimal constraint subset | Implement common validity checks used by WPT | Good ROI | Incomplete by design | **Recommended** |
| C. Full validity API | `checkValidity`, `reportValidity`, `validity`, all pseudos | Correct | Large scope | Later |

### Recommended design

Implement minimal `nb_element_matches_validity_pseudo(NbNode*, pseudo)`:

- `:required` - element has required attribute and is a supported form control.
- `:optional` - supported form control not required.
- `:invalid` - candidate is a form control/fieldset/form element subject to constraint validation and fails constraints; start with `required` + valueMissing, `pattern`, `typeMismatch` only if needed by tests.
- `:valid` - subject to constraint validation and not invalid.

Start with elements observed in failing WPTs (input/select/textarea/button/fieldset/form as needed). Add explicit TODOs for unsupported constraints.

### Migration plan
1. Inspect Element-closest remaining 2 subtests; identify exact elements/pseudos.
2. Add selector pseudo parsing/matching for `:valid/:invalid/:required/:optional`.
3. Implement minimal validity helper with narrow semantics.
4. Run Element-closest and selector validity-related WPTs.
5. Extend only when a measured WPT demands it.

### Risks
- Overbroad invalidity can affect real pages.
- Missing form-owner/fieldset behavior may pass narrow tests but fail others.

### Acceptance/tests
- `Element-closest.html` 27/29 -> 29/29.
- No regressions in selector suites.
- Add/record probes for `:required/:optional` if touched.

### Motivation
Contained fix with clear gain; closes a known selector gap without model upheaval.

---

## Blocker 6 — Document/Parser Child Model & Doctype Identity

### Outline
- **Problem:** Real document childNodes/doctype/comment ordering and identity are not fully modeled.
- **Impact:** `Document-doctype.html` 1/2; prior attempt to add synthetic `document.childNodes` getter exposed missing leading comment and identity/order mismatch.
- **Classification:** parser + document binding model; small but must be correct.

### Current state
- install_dom creates synthetic JS doctype object and sets `document.doctype`.
- g_dom_root contains parsed nodes; leading comment/doctype representation may not be first-class NbNode children in the same identity model expected by WPT.
- Real document has no canonical childNodes getter (previous patch reverted).

### Constraints
- Doctype/comment nodes need stable identity across `document.childNodes`, `document.doctype`, `childNodes[0]` etc.
- Parser currently skips comments in some paths; WPT may require them.
- Must not break documentElement/body/head/document.doctype getters.

### Options

| Option | Summary | Pros | Cons | Verdict |
|---|---|---|---|---|
| A. Synthetic childNodes array | Build array from known pieces | Easy | Wrong identity/order | No |
| B. Backed by NbNode tree | Make doctype/comment real nodes in g_dom_root and expose live/array view consistently | Correct | Parser changes needed | **Recommended** |
| C. JS-only aliases | Keep C tree as-is, alias JS objects | Fragile | Identity drift | No |

### Recommended design
- Parse/represent doctype and leading comments as NbNode children of document root when present.
- `document.childNodes` getter returns a NodeList/array view backed by root children.
- `document.doctype` returns the same object as the doctype child node.
- Preserve insertion order: comments/doctype/html as they appear.

### Migration plan
1. Inspect parser (`nb_dom.c`/parse path) for comment/doctype handling.
2. Add NbNode kinds/tags for comment/doctype if missing.
3. Ensure `nb_serialize/nb_dom_load` roundtrip them.
4. Expose document.childNodes backed by root.
5. Re-test `Document-doctype.html`.

### Risks
- Comment preservation may affect whitespace/text node behavior.
- Serialization format compatibility.

### Acceptance/tests
- `Document-doctype.html` 1/2 -> 2/2.
- No regressions in document structure tests.

### Motivation
Small model inconsistency; cheap to fix once node identity rules are clear, but dangerous to fake.

---

## Cross-cutting program plan

### Sequence

| Phase | Blockers | Goal | Risk |
|---|---|---|---|
| P1 Quick wins | 2A (easy cases), 5 | Measurable WPT gains with low model risk | Low-medium |
| P2 Measurement | 4A | Env-noise manifest, better targeting | Low |
| P3 URL cleanup | 3 near-term | Fix non-NUL URL 5 remainder where possible | Low-medium |
| P4 Model design docs -> impl | 1, 3B, 6 | Correct attr/storage/document identity | High |
| P5 Deep runtime | 2B, 4B | Exotic collections, selective iframe/realm | High |

### Definition of done for a blocker slice
- Scoped files only; explicit pathspec commit on `opencode`.
- `./build.sh` in `.../&.hq-apps/network` => `BUILD_RC=0`.
- Targeted WPT/manual evidence captured (page.state, WPTLOG, or test log path).
- No temp probes left behind.
- Regression check for adjacent suites touched.
- Full `setsid bash tests/nb_all_tests.sh` before broad “green/progress” claims.

### Anti-goals
- No fake passes by weakening tests/harness.
- No broad refactor without a measured target and rollback path.
- No claiming env-noise as semantic fix.
- No sweeping unrelated files/runtime state into commits.

## Immediate next candidates (from this design)

1. **HTMLCollection-supported-property-names 5/6 -> 6/6**: inspect the expando-shadows-later-added-named-property case; implement only if Proxy invariant-safe.
2. **Element-closest 27/29 -> 29/29**: minimal `:invalid` support behind a narrow validity helper.
3. **URL 892/897 -> 894/897**: isolate non-NUL trailing-space and diag5 artifact failures.
4. **Env-noise manifest**: document top blocked WPTs by class before more iframe work.

These are the best ROI because they are measurable, localized, and do not require landing the NbAttr refactor first.