pchq-overlay: this game's own versions of pc-hq instance config files. pchq_instance_init.sh (the shared init every board launcher runs, D300 P2) copies every file here over <app>/rpg-space-pchq/pieces/system/ at each launch
(the instance folder is gitignored and pchq_instance_init.sh does not overwrite a file that exists except its two logged cases (refresh of a provably untouched stale copy, and these overlay files), so the overlay is the place for this game's own version).
keybinds.pdl  = the shared pc-hq keys, ctx_menu moved to o (111) and HOSTKEY rows that forward m (109 mine) and b (98 build) to this skin's state/interact_relay.txt (engine bv_menu_input.c pdl_hostkey).
view.pdl      = ent_bar_hero=0 (the hero is not in the bottom bar).
