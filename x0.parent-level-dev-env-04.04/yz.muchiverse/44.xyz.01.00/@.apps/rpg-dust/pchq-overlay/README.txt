pchq-overlay: this game's own versions of pc-hq instance config files. board/open_board.sh copies every file here over <app>/rpg-dust-pchq/pieces/system/ at each launch
(the instance folder is gitignored and pchq_instance_init.sh never overwrites it, so a tuned file there would be lost).
keybinds.pdl  = the shared pc-hq keys, ctx_menu moved to k (107; it was o until 2026-12-28, which D152 made the bird's-eye camera key) and HOSTKEY rows that forward m (109 mine) and b (98 build) to this skin's state/interact_relay.txt (engine bv_menu_input.c pdl_hostkey).
view.pdl      = ent_bar_hero=0 (the hero is not in the bottom bar).
