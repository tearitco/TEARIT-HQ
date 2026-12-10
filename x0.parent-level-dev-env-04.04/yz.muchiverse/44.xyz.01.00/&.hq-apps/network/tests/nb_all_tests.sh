#!/bin/bash
# nb_all_tests.sh - run every browser test, in the order they depend on.
#
#   1. nb_projection_test.sh  must run FIRST and the browser must be
#      ALREADY RUNNING: it asserts projection invariants against the live
#      manager and dumps a real frame.
#   2. nb_layout_test.sh      drives the same running manager through each
#      fixture and diffs golden snapshots.
#   3. nb_form_test.sh        hermetic (sandbox house root), no browser.
#
# Note the shared dependency: 2 and 3 do not launch a browser, and 1 and 2
# will happily test a STALE manager left over from an older build. Relaunch
# after rebuilding, or you are diffing the previous binary's output.
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
HR="$(cd "$HERE/../../.." && pwd)"
RC=0

# Hermetic worker gates first (2026-11-02): no window, no renderer, no
# network - each drives the worker directly through tests/nb_probe.py. They
# run before anything that needs a live browser so a broken engine is obvious
# immediately rather than after ten minutes of browser-dependent suite, and
# they are the only coverage for the byte-level paths (atob, UTF-8, entropy)
# where a bug is invisible to any ASCII-only test.
# The five worker-primitive gates (atob, element methods, crypto entropy, text/blob, @media) are PAL CASES now (2026-11-08; no new .sh, AGENTS.md):
#   &.widgits/_shared-lib/harness/{nb_atob,nb_element_methods,nb_crypto_random,nb_text_blob,nb_media}.pal  (run each from that folder: prisc+x <name>.pal)
# nb_shot.pal is the exception: it IS wired into this runner below, opt-in
# via NB_CHROME_OK=1 (needs node + puppeteer + chromium + harness ops built).
# nb_sweep.pal (NB_SWEEP_OK) and nb_wpt.pal / nb_wpt_reftest.pal (NB_WPT_OK)
# are wired in the same opt-in way at the end; all need the chrome worker.
# Probes are data in harness/fixtures/nb_probes/*.js. They need ops/+x/nb_js_worker.+x built from CURRENT source (needs wasm3, see the audit doc P1-5).
echo "########## worker primitives: see the pal cases listed in the comment above (not run from this shell runner)"

echo
echo "########## MutationObserver delivers real DOM mutation records (hermetic)"
bash "$HERE/nb_mutation_observer_test.sh" || RC=1

echo
echo "########## IntersectionObserver initial entries use real geometry (hermetic)"
bash "$HERE/nb_intersection_observer_test.sh" || RC=1

echo
echo "########## ResizeObserver initial entries use real geometry (hermetic)"
bash "$HERE/nb_resize_observer_test.sh" || RC=1

echo
echo "########## Page-driven scroll + IntersectionObserver crossings (hermetic)"
bash "$HERE/nb_scroll_test.sh" || RC=1

echo
echo "########## DOMParser delivers parsed documents (hermetic)"
bash "$HERE/nb_domparser_test.sh" || RC=1

echo
echo "########## XMLSerializer + outerHTML deliver real markup (hermetic)"
bash "$HERE/nb_serializer_test.sh" || RC=1

echo
echo "########## PerformanceObserver delivers User Timing marks (hermetic)"
bash "$HERE/nb_perf_observer_test.sh" || RC=1

echo
echo "########## Range and Selection select real content (hermetic)"
bash "$HERE/nb_range_selection_test.sh" || RC=1

echo
echo "########## Text data edits deliver characterData records (hermetic)"
bash "$HERE/nb_character_data_test.sh" || RC=1

echo
echo "########## NodeList and HTMLCollection query surfaces (hermetic)"
bash "$HERE/nb_nodelist_test.sh" || RC=1

echo
echo "########## dataset is a live DOMStringMap (hermetic)"
bash "$HERE/nb_dataset_test.sh" || RC=1

echo
echo "########## Record and token surfaces carry real types (hermetic)"
bash "$HERE/nb_collection_records_test.sh" || RC=1

echo
echo "########## Live document collections and localName (hermetic)"
bash "$HERE/nb_document_collections_test.sh" || RC=1

echo
echo "########## insertAdjacentHTML/Text/Element insert real nodes (hermetic)"
bash "$HERE/nb_insert_adjacent_test.sh" || RC=1

echo
echo "########## Sibling/child navigation accessors read the live tree (hermetic)"
bash "$HERE/nb_sibling_nav_test.sh" || RC=1

echo
echo "########## Parsed text is a real #text node + renders once (hermetic)"
bash "$HERE/nb_parse_text_nodes_test.sh" || RC=1

echo
echo "########## display:none subtrees do not project RENDER rows (hermetic)"
bash "$HERE/nb_display_none_proj_test.sh" || RC=1

echo
echo "########## textContent assignment authors a real Text node (hermetic)"
bash "$HERE/nb_text_content_test.sh" || RC=1

echo
echo "########## DocumentFragment is a real movable node (hermetic)"
bash "$HERE/nb_document_fragment_test.sh" || RC=1

echo
echo "########## raw-text elements keep their content (folded + tree)"
bash "$HERE/nb_raw_text_test.sh" || RC=1

echo
echo "########## HTML serialization escapes and outerHTML writes (hermetic)"
bash "$HERE/nb_html_serialize_test.sh" || RC=1

echo
echo "########## attribute values are markup-safe + entities decode (hermetic)"
bash "$HERE/nb_attrs_serialize_test.sh" || RC=1

echo
echo "########## DOMParser document surface (hermetic)"
bash "$HERE/nb_parsed_doc_test.sh" || RC=1

echo
echo "########## live document.title sync (hermetic)"
bash "$HERE/nb_live_title_test.sh" || RC=1

echo
echo "########## permissive raw-text/RCDATA end tags (hermetic)"
bash "$HERE/nb_rawtext_close_test.sh" || RC=1

echo
echo "########## xmp/iframe/noembed/noframes/plaintext raw-text (hermetic)"
bash "$HERE/nb_rawtext_elements_test.sh" || RC=1

echo
echo "########## live and parsed document metadata (hermetic)"
bash "$HERE/nb_doc_metadata_test.sh" || RC=1

echo
echo "########## ownerDocument propagation (live + parsed docs, factories)"
bash "$HERE/nb_owner_document_test.sh" || RC=1

echo
echo "########## importNode/adoptNode (owner retarget, detach, clone)"
bash "$HERE/nb_import_adopt_test.sh" || RC=1

echo
echo "########## parser attribute canonicalization (safe serialized attrs)"
bash "$HERE/nb_attr_canonical_test.sh" || RC=1

echo
echo "########## element attribute helpers (getAttributeNames/hasAttributes/toggleAttribute)"
bash "$HERE/nb_attr_api_test.sh" || RC=1

echo
echo "########## cloneNode deep/default semantics (element/text/comment/fragment)"
bash "$HERE/nb_clone_deep_test.sh" || RC=1

echo
echo "########## Node.isSameNode identity semantics"
bash "$HERE/nb_issamenode_test.sh" || RC=1

echo
echo "########## Node.hasChildNodes reflects child presence"
bash "$HERE/nb_haschildnodes_test.sh" || RC=1

echo
echo "########## Node.isConnected and Node.getRootNode"
bash "$HERE/nb_node_root_connected_test.sh" || RC=1

echo
echo "########## Node.normalize merges adjacent text nodes recursively"
bash "$HERE/nb_normalize_test.sh" || RC=1

echo
echo "########## CharacterData ChildNode methods (text/comment remove/before/after/replaceWith)"
bash "$HERE/nb_characterdata_childnode_test.sh" || RC=1

echo
echo "########## CharacterData length and data methods (text/comment)"
bash "$HERE/nb_characterdata_test.sh" || RC=1

echo
echo "########## Text.wholeText and Text.splitText"
bash "$HERE/nb_text_whole_split_test.sh" || RC=1

echo
echo "########## NodeList/HTMLCollection forEach, iterator, item"
bash "$HERE/nb_collection_iter_test.sh" || RC=1

echo
echo "########## Node.compareDocumentPosition and DOCUMENT_POSITION_* constants"
bash "$HERE/nb_compare_document_position_test.sh" || RC=1

echo
echo "########## comment nodes (createComment, parse/preserve, serialize)"
bash "$HERE/nb_comment_node_test.sh" || RC=1

echo
echo "########## comment serialization safety (-->, --!> escaped)"
bash "$HERE/nb_comment_serialize_test.sh" || RC=1

echo
echo "########## XML comment serialization well-formedness (XMLSerializer)"
bash "$HERE/nb_xml_comment_serialize_test.sh" || RC=1

echo
echo "########## Viewport scroll metrics read the real box model (hermetic)"
bash "$HERE/nb_scroll_metrics_test.sh" || RC=1

echo
echo "########## matchMedia evaluates the real viewport (hermetic)"
bash "$HERE/nb_match_media_test.sh" || RC=1



echo
echo "########## G2.6 recognized-property list complete, drops total (hermetic)"
bash "$HERE/nb_css_props_test.sh" || RC=1



echo
# WebAssembly has its own suite and needs only python3 (it was also missing
# from this runner before 2026-11-04), so it belongs in the hermetic group.
echo "########## WebAssembly executes scalar exports, memory, globals, JS imports (hermetic)"
bash "$HERE/nb_wasm_test.sh" || RC=1

echo
echo "########## projection invariants (needs a running browser)"
bash "$HERE/nb_projection_test.sh" || RC=1

echo
echo "########## layout snapshots (needs the same running browser)"
bash "$HERE/nb_layout_test.sh" || RC=1

echo
echo "########## inline span grouping contract (needs the browser)"
sh "$HERE/nb_span_test.sh" || RC=1

echo
echo "########## table columns (needs the browser)"
sh "$HERE/nb_table_test.sh" || RC=1

echo
echo "########## table computed widths (hermetic: scratch manager + own fixture window)"
sh "$HERE/nb_table_width_test.sh" || RC=1

echo
echo "########## table spans (hermetic: scratch fetch of span fixture)"
sh "$HERE/nb_table_span_test.sh" || RC=1

echo
echo "########## history bound (needs the browser)"
sh "$HERE/nb_history_test.sh" || RC=1

echo
echo "########## span hover highlight (hermetic: own fixture window)"
sh "$HERE/nb_hover_test.sh" || RC=1

echo
echo "########## span digit slots (hermetic: own fixture window)"
sh "$HERE/nb_span_digit_test.sh" || RC=1

echo
echo "########## span range selection (hermetic: own fixture window)"
sh "$HERE/nb_span_select_test.sh" || RC=1

echo
echo "########## span mouse drag-select (hermetic: own fixture window)"
sh "$HERE/nb_span_drag_test.sh" || RC=1

echo
echo "########## theme readability (static + hermetic fixture window)"
sh "$HERE/nb_theme_test.sh" || RC=1

echo
echo "########## form gate (hermetic)"
sh "$HERE/nb_form_test.sh" || RC=1

echo
echo "########## autofill (hermetic: sandbox house root + the real origin C)"
sh "$HERE/nb_autofill_test.sh" || RC=1

echo
echo "########## find in page (live browser: state + painted band)"
sh "$HERE/nb_find_test.sh" || RC=1

echo
echo "########## row-run selection + copy (hermetic: own fixture window)"
sh "$HERE/nb_selrun_test.sh" || RC=1

echo
echo "########## page zoom (hermetic: own fixture window)"
sh "$HERE/nb_zoom_test.sh" || RC=1

echo
echo "########## downloads (scratch house + a real fetch from a throwaway server)"
sh "$HERE/nb_download_test.sh" || RC=1

echo
echo "########## page print (scratch house: projected page -> PDF)"
sh "$HERE/nb_print_test.sh" || RC=1

echo
echo "########## G1.1 live timer (worker tick loop; hermetic, no browser)"
sh "$HERE/nb_timer_test.sh" || RC=1

echo
echo "########## G1.1 live timer, MANAGER side (scratch house + real push)"
sh "$HERE/nb_tick_live_test.sh" || RC=1

echo
echo "########## G1.3 negative: an idle page must push nothing"
sh "$HERE/nb_push_quiet_test.sh" || RC=1

echo
echo "########## G1.4 focus safety (armed cli_io survives republish churn)"
sh "$HERE/nb_focus_safety_test.sh" || RC=1

echo
echo "########## G1.5 SPA click-through (re-render, never a reload)"
sh "$HERE/nb_spa_click_test.sh" || RC=1

echo
echo "########## G1.6 canvas liveness (>= 2 distinct PNGs in 5 s)"
sh "$HERE/nb_canvas_test.sh" || RC=1

echo "########## IMG1 local <img> -> sprite end-to-end (scratch manager)"
sh "$HERE/nb_img_local_test.sh" || RC=1

echo
echo "########## G1.2 rAF loop (>= 10 fps for 3 s, no CPU runaway)"
sh "$HERE/nb_raf_test.sh" || RC=1

echo
echo "########## G2.1 box tree (computed w/h + strictly increasing y per depth)"
sh "$HERE/nb_geometry_test.sh" || RC=1

echo
echo "########## G2.2 the worker's box tree vs the painted pixels (live browser)"
sh "$HERE/nb_gbcr_test.sh" || RC=1

echo
echo "########## G2.2b the scrollbar gutter is CONDITIONAL (both directions, live browser)"
sh "$HERE/nb_gutter_test.sh" || RC=1

echo
# G2.3/G2.4 were KPIs with their own suites but the suites were NOT in this
# runner (found 2026-11-04), so "K1 ALL TESTS PASS" did not actually cover
# flex or grid - a regression there would have gone unnoticed while the
# ledger said the KPIs were green. They need the live browser, so they sit
# here beside G2.2 rather than in the hermetic group at the top.
echo "########## G2.3 display:flex lays children in a row (live browser)"
sh "$HERE/nb_flex_test.sh" || RC=1

echo
echo "########## G2.4 grid-template-columns honoured (live browser)"
sh "$HERE/nb_grid_test.sh" || RC=1

echo
echo "########## G2.5 @media rules apply by viewport (live browser)"
sh "$HERE/nb_media_test.sh" || RC=1

echo
echo "########## content-row reachability (live browser + own opt-in fixture)"
sh "$HERE/nb_reach_test.sh" || RC=1

echo
echo "########## video playhead bar (hermetic: own fixture window)"
sh "$HERE/nb_bar_test.sh" || RC=1

echo
echo "########## chrome SHOT protocol (pal case nb_shot, opt-in NB_CHROME_OK)"
if [ -n "${NB_CHROME_OK:-}" ]; then
    _HARNESS="$HR/&.widgits/_shared-lib/harness"
    mkdir -p "$_HARNESS/results"
    ( cd "$_HARNESS" && NB_CHROME_OK=1 ./ops/+x/harness_case_op.+x cases/nb_shot.pdl && ./ops/+x/harness_verdict_op.+x cases/nb_shot.pdl ) || RC=1
else
    echo "SKIP nb_shot (set NB_CHROME_OK=1 with node+puppeteer+chromium to run)"
fi

echo
echo "########## top-sites sweep (pal case nb_sweep, opt-in NB_SWEEP_OK; live network, minutes)"
if [ -n "${NB_SWEEP_OK:-}" ]; then
    _HARNESS="$HR/&.widgits/_shared-lib/harness"
    mkdir -p "$_HARNESS/results"
    ( cd "$_HARNESS" && NB_SWEEP_OK=1 ./ops/+x/harness_case_op.+x cases/nb_sweep.pdl && ./ops/+x/harness_verdict_op.+x cases/nb_sweep.pdl ) || RC=1
else
    echo "SKIP nb_sweep (set NB_SWEEP_OK=1 to run the live top-10 sweep)"
fi

echo
echo "########## WPT corpus through the DEFAULT QuickJS path (pal case nb_wpt_quickjs)"
_HARNESS="$HR/&.widgits/_shared-lib/harness"
mkdir -p "$_HARNESS/results"
( cd "$_HARNESS" && ./ops/+x/harness_case_op.+x cases/nb_wpt_quickjs.pdl && ./ops/+x/harness_verdict_op.+x cases/nb_wpt_quickjs.pdl ) || RC=1

echo
echo "########## WPT yardstick (pal cases nb_wpt + nb_wpt_reftest, opt-in NB_WPT_OK)"
if [ -n "${NB_WPT_OK:-}" ]; then
    _HARNESS="$HR/&.widgits/_shared-lib/harness"
    mkdir -p "$_HARNESS/results"
    ( cd "$_HARNESS" && NB_WPT_OK=1 ./ops/+x/harness_case_op.+x cases/nb_wpt.pdl && ./ops/+x/harness_verdict_op.+x cases/nb_wpt.pdl ) || RC=1
    ( cd "$_HARNESS" && NB_WPT_OK=1 ./ops/+x/harness_case_op.+x cases/nb_wpt_reftest.pdl && ./ops/+x/harness_verdict_op.+x cases/nb_wpt_reftest.pdl ) || RC=1
else
    echo "SKIP nb_wpt (set NB_WPT_OK=1 with node+puppeteer+chromium to run)"
fi

echo
[ "$RC" -eq 0 ] && echo "ALL TESTS PASS" || echo "SOME TESTS FAILED"
exit $RC