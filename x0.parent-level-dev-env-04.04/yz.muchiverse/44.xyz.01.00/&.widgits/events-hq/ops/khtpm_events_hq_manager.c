/* khtpm_events_hq_manager.c — events-hq's MANAGER binary (Stage 2d
 * shell/manager split, same real mechanism proven on db-hq - see
 * local-2do-15.txt's own "Stage 2d shell/manager split CORRECTED TO THE
 * REAL MECHANISM" entry). Launched by khtpm_events_hq_render.c's own
 * main() via a real fork()+execv() reading dashboard.chtpm's <module
 * src="..."/> tag - not an external launcher script.
 *
 * Real per-entity scoping (events-hq is LEGITIMATELY multi-instance -
 * one process pair per entity, see button.sh's own same_entity_pids()
 * guard): this manager takes the SAME 3 args the shell already does
 * (house_root, pkg_dir, entity_label) and keeps ALL its state files
 * INSIDE pkg_dir/.hq_manager/ - since pkg_dir is already per-entity
 * (each entity has its own event_pkg/), this gives natural isolation
 * with zero extra namespacing work, unlike db-hq's #.desktop/ files
 * (db-hq is single-instance, so a flat shared location was fine there;
 * events-hq is not, so it can't reuse that shape as-is).
 *
 * Owns EVERYTHING that used to be khtpm_events_hq_render.c's own
 * business logic (load_pages/load_condition/load_commands/compile_page/
 * append_node_and_compile, moved here near-verbatim):
 *   - scans pkg_dir/pages/ every poll, publishes sorted page list to
 *     pkg_dir/.hq_manager/pages.state.txt.
 *   - reads pkg_dir/.hq_manager/selected_page.txt (the shell writes
 *     this whenever the user switches page tabs) to know which page's
 *     condition.pdl + event.ir.pdl to read; publishes trigger + command
 *     list to pkg_dir/.hq_manager/page.state.txt.
 *   - polls pkg_dir/.hq_manager/action.txt for a pending
 *     "append:<type>|<params_line>" request (the shell writes this when
 *     the user submits the "add command" picker); on seeing one, does
 *     the real event.ir.pdl append + event.pal recompile (the exact
 *     compile_page() logic, ported line-for-line from ez_menu_input.c
 *     originally, now living here instead of the shell), then clears
 *     the request and republishes page.state.txt with the new command.
 *
 * All file I/O uses atomic tmp-write-then-rename for state publishes,
 * same convention khtpm_taskbar_manager.c's own registry writes use. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <ctype.h>
#include <time.h>

#define PATH_BUF 4096
#define MAX_PAGES 16
#define MAX_CMDS 64
#define MAX_REGISTRY_CMDS 512      /* was 48: the registry now has 135 commands and load_command_registry stopped reading at the cap with no message, so every command after the 48th (rpg_pvp_hq_verb, game_dev_hq_verb, ...) compiled to a cmd_N.sh with no exec line (found 2026-10-20 editing a verb page) */
#define MAX_FIELDS 4

static char g_house_root[PATH_BUF];
static char g_pkg_dir[PATH_BUF];
static char g_entity_label[128];

static char g_pages_state_path[PATH_BUF];
static char g_selected_page_path[PATH_BUF];
static char g_page_state_path[PATH_BUF];
static char g_action_path[PATH_BUF];
static char g_mgr_dir[PATH_BUF];

static char g_pages[MAX_PAGES][64];
static int g_n_pages = 0;
static int g_current_page = 0;

static void page_dir(char *out, size_t outsz, int page_idx) {
    snprintf(out, outsz, "%s/pages/%s", g_pkg_dir, g_pages[page_idx]);
}

static void publish_pages(void) {
    char pages_root[PATH_BUF];
    snprintf(pages_root, sizeof(pages_root), "%s/pages", g_pkg_dir);
    if (access(pages_root, F_OK) != 0) mkdir(pages_root, 0755);
    DIR *d = opendir(pages_root);
    int n = 0;
    if (d) {
        struct dirent *de;
        while ((de = readdir(d)) && n < MAX_PAGES) {
            if (de->d_name[0] == '.') continue;
            if (strncmp(de->d_name, "page_", 5) != 0) continue;
            snprintf(g_pages[n], sizeof(g_pages[0]), "%s", de->d_name);
            n++;
        }
        closedir(d);
        for (int i = 0; i < n - 1; i++)
            for (int j = i + 1; j < n; j++)
                if (atoi(g_pages[j] + 5) < atoi(g_pages[i] + 5)) {
                    char t[64]; snprintf(t, sizeof(t), "%s", g_pages[i]);
                    snprintf(g_pages[i], sizeof(g_pages[i]), "%s", g_pages[j]);
                    snprintf(g_pages[j], sizeof(g_pages[j]), "%s", t);
                }
    }
    if (n == 0) {
        /* real, not a stub - matches the shell's own old lazy-scaffold
         * behavior (event-ez creates pages lazily too). */
        char p1[PATH_BUF]; snprintf(p1, sizeof(p1), "%s/page_1", pages_root);
        mkdir(p1, 0755);
        snprintf(g_pages[0], sizeof(g_pages[0]), "page_1");
        n = 1;
    }
    g_n_pages = n;
    if (g_current_page >= g_n_pages) g_current_page = 0;

    char tmp[PATH_BUF];
    snprintf(tmp, sizeof(tmp), "%s.tmp", g_pages_state_path);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    for (int i = 0; i < g_n_pages; i++) fprintf(f, "%s\n", g_pages[i]);
    fclose(f);
    rename(tmp, g_pages_state_path);
}

static void read_selected_page(void) {
    FILE *f = fopen(g_selected_page_path, "r");
    if (!f) return;
    char line[64] = "";
    if (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = '\0';
        for (int i = 0; i < g_n_pages; i++) {
            if (strcmp(g_pages[i], line) == 0) { g_current_page = i; break; }
        }
    }
    fclose(f);
}

/* REAL, 2026-08-26 (direct instruction: "we never hardcode stuff,
 * always keeping things super modular and abstract" - full rationale
 * in #.ref/menu/EVENT-COMMAND-REGISTRY-ARCHITECTURE.md) - a data-driven
 * command registry, replacing the hardcoded per-type if/else chain
 * compile_page() used to have. Modeled directly on #.haiku+/tpmos-re-
 * dox/fo-menu-sys.md's own real, documented pattern (a METHOD row's
 * VALUE is a dispatch template, substituted and exec'd generically -
 * the manager never hardcodes what "feed" or "play" means). Adding a
 * new SIMPLE command (wraps one real op with substituted string params
 * - true of almost every event command) now means editing ONLY
 * #.ref/menu/event_commands.registry.pdl - zero recompile.
 *
 * Genuinely compiler-shaped commands (Conditional Branch - needs real
 * branch/jump target computation, not string substitution) are the
 * deliberate, documented exception and stay hardcoded below this
 * engine, same as prisc+x's own opcode set is unavoidably C - see the
 * architecture doc for the full reasoning on where that line is. */
#define MAX_PAL_LINES 16
typedef struct {
    char type[48];
    char label[64];
    char field1[64];
    char field2[64];
    char param_names[MAX_FIELDS][32];
    int n_params;
    char tmpl[512];
    char pal_lines[MAX_PAL_LINES][256];
    int n_pal;
} CommandDef;

static CommandDef g_registry[MAX_REGISTRY_CMDS];
static int g_n_registry = 0;
static time_t g_registry_mtime = 0;

static void registry_path(char *out, size_t outsz) {
    snprintf(out, outsz, "%s/#.ref/menu/event_commands.registry.pdl", g_house_root);
}

/* Re-reads the registry only when its mtime changes - a live edit to
 * the .pdl (adding a new command type) takes effect on the very next
 * poll tick, no manager restart needed either. */
static void load_command_registry(void) {
    char path[PATH_BUF];
    registry_path(path, sizeof(path));
    struct stat st;
    if (stat(path, &st) != 0) return;
    if (st.st_mtime == g_registry_mtime && g_n_registry > 0) return;
    g_registry_mtime = st.st_mtime;
    g_n_registry = 0;
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[600];
    CommandDef *cur = NULL;
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = '\0';
        char *p = line;
        while (*p == ' ') p++;
        if (strncmp(p, "COMMAND ", 8) == 0) {
            if (g_n_registry >= MAX_REGISTRY_CMDS) { fprintf(stderr, "khtpm_events_hq_manager: command registry has more than %d commands, the rest are NOT loaded\n", MAX_REGISTRY_CMDS); break; }
            cur = &g_registry[g_n_registry++];
            memset(cur, 0, sizeof(*cur));
            snprintf(cur->type, sizeof(cur->type), "%s", p + 8);
        } else if (!cur) {
            continue;
        } else if (strncmp(p, "LABEL ", 6) == 0) {
            snprintf(cur->label, sizeof(cur->label), "%s", p + 6);
        } else if (strncmp(p, "FIELD1 ", 7) == 0) {
            snprintf(cur->field1, sizeof(cur->field1), "%s", p + 7);
        } else if (strncmp(p, "FIELD2 ", 7) == 0) {
            snprintf(cur->field2, sizeof(cur->field2), "%s", p + 7);
        } else if (strncmp(p, "PARAMS ", 7) == 0) {
            cur->n_params = 0;
            char *tok = p + 7, *comma;
            while (tok && *tok && cur->n_params < MAX_FIELDS) {
                comma = strchr(tok, ',');
                size_t l = comma ? (size_t)(comma - tok) : strlen(tok);
                if (l >= sizeof(cur->param_names[0])) l = sizeof(cur->param_names[0]) - 1;
                memcpy(cur->param_names[cur->n_params], tok, l);
                cur->param_names[cur->n_params][l] = '\0';
                cur->n_params++;
                tok = comma ? comma + 1 : NULL;
            }
        } else if (strncmp(p, "TEMPLATE ", 9) == 0) {
            snprintf(cur->tmpl, sizeof(cur->tmpl), "%s", p + 9);
        } else if (strncmp(p, "PAL ", 4) == 0) {
            if (cur->n_pal < MAX_PAL_LINES) {
                snprintf(cur->pal_lines[cur->n_pal], sizeof(cur->pal_lines[0]), "%s", p + 4);
                cur->n_pal++;
            }
        } else if (strcmp(p, "END") == 0) {
            cur = NULL;
        }
    }
    fclose(f);
}

static CommandDef *find_command_def(const char *type) {
    load_command_registry();
    for (int i = 0; i < g_n_registry; i++)
        if (strcmp(g_registry[i].type, type) == 0) return &g_registry[i];
    return NULL;
}

/* Splits a NODE line's params blob ("text=Hello there|speaker=Bob" or
 * a bare "amount=5") into key/value pairs. '|' is the real field
 * separator (values may contain spaces/commas freely - only a literal
 * '|' is disallowed, same restriction this house's other text fields
 * already carry, e.g. onClick quoting). */
static void parse_params(const char *params_line, char keys[MAX_FIELDS][32], char vals[MAX_FIELDS][256], int *n_out) {
    int n = 0;
    const char *p = params_line;
    while (*p && n < MAX_FIELDS) {
        const char *bar = strchr(p, '|');
        size_t seglen = bar ? (size_t)(bar - p) : strlen(p);
        char seg[300];
        if (seglen >= sizeof(seg)) seglen = sizeof(seg) - 1;
        memcpy(seg, p, seglen); seg[seglen] = '\0';
        char *eq = strchr(seg, '=');
        if (eq) {
            *eq = '\0';
            snprintf(keys[n], 32, "%s", seg);
            snprintf(vals[n], 256, "%s", eq + 1);
        } else {
            snprintf(keys[n], 32, "%s", seg);
            vals[n][0] = '\0';
        }
        n++;
        if (!bar) break;
        p = bar + 1;
    }
    *n_out = n;
}

static const char *lookup_value(char keys[MAX_FIELDS][32], char vals[MAX_FIELDS][PATH_BUF], int n, const char *key) {
    for (int i = 0; i < n; i++) if (strcmp(keys[i], key) == 0) return vals[i];
    return "";
}

/* Convert old space-separated format to new pipe-separated format.
 * OLD: "choices=Say hello,Wave,Ignore default=0"
 * NEW: "choices=Say hello,Wave,Ignore|default=0"
 * Uses the registry to know which param names to expect, so we can find
 * value boundaries even when values contain spaces. */
static void convert_params_to_new_format(const char *old_params, const char *cmd_type, char *out, size_t outsz) {
    CommandDef *def = find_command_def(cmd_type);
    if (strchr(old_params, '|')) { snprintf(out, outsz, "%s", old_params); return; }   /* already key=value|key=value: converting it again repeated the later fields inside the earlier ones (3 and 4 field commands) */
    if (!def) {
        snprintf(out, outsz, "%s", old_params);
        return;
    }
    out[0] = '\0';
    for (int i = 0; i < def->n_params && i < MAX_FIELDS; i++) {
        const char *key = def->param_names[i];
        char search[64]; snprintf(search, sizeof(search), "%s=", key);
        const char *start = strstr(old_params, search);
        if (!start) continue;
        start += strlen(search);
        const char *end = start;
        if (i + 1 < def->n_params) {
            const char *next_key = def->param_names[i + 1];
            char next_search[64]; snprintf(next_search, sizeof(next_search), " %s=", next_key);
            const char *next_pos = strstr(end, next_search);
            if (next_pos) end = next_pos;
            else end = old_params + strlen(old_params);
        } else {
            end = old_params + strlen(old_params);
        }
        size_t val_len = (size_t)(end - start);
        while (val_len > 0 && start[val_len - 1] == ' ') val_len--;
        char seg[300]; snprintf(seg, sizeof(seg), "%s=%.*s", key, (int)val_len, start);
        if (i > 0) strncat(out, "|", outsz - strlen(out) - 1);
        strncat(out, seg, outsz - strlen(out) - 1);
    }
}

/* Expands {key} substitutions and [optional {key} segments] - see
 * event_commands.registry.pdl's own header comment for the exact
 * syntax contract. No nesting; that's a deliberate simplicity limit,
 * not an oversight - every real command so far needs at most one
 * optional trailing field. */
static void expand_template(const char *tmpl, char keys[MAX_FIELDS][32], char vals[MAX_FIELDS][PATH_BUF], int n, char *out, size_t outsz) {
    size_t oi = 0;
    const char *p = tmpl;
    while (*p && oi + 1 < outsz) {
        if (*p == '[') {
            const char *close = strchr(p, ']');
            if (!close) { out[oi++] = *p++; continue; }
            char seg[128]; size_t seglen = (size_t)(close - p - 1);
            if (seglen >= sizeof(seg)) seglen = sizeof(seg) - 1;
            memcpy(seg, p + 1, seglen); seg[seglen] = '\0';
            char *ob = strchr(seg, '{'), *cb = ob ? strchr(ob, '}') : NULL;
            int keep = 1;
            if (ob && cb) {
                char kk[32]; size_t kl = (size_t)(cb - ob - 1);
                if (kl >= sizeof(kk)) kl = sizeof(kk) - 1;
                memcpy(kk, ob + 1, kl); kk[kl] = '\0';
                keep = (lookup_value(keys, vals, n, kk)[0] != '\0');
            }
            if (keep) {
                char expanded[PATH_BUF];
                expand_template(seg, keys, vals, n, expanded, sizeof(expanded));
                size_t el = strlen(expanded);
                if (oi + el + 1 < outsz) { memcpy(out + oi, expanded, el); oi += el; }
            }
            p = close + 1;
        } else if (*p == '{') {
            const char *close = strchr(p, '}');
            if (!close) { out[oi++] = *p++; continue; }
            char kk[32]; size_t kl = (size_t)(close - p - 1);
            if (kl >= sizeof(kk)) kl = sizeof(kk) - 1;
            memcpy(kk, p + 1, kl); kk[kl] = '\0';
            const char *v = lookup_value(keys, vals, n, kk);
            size_t vl = strlen(v);
            if (oi + vl + 1 < outsz) { memcpy(out + oi, v, vl); oi += vl; }
            p = close + 1;
        } else {
            out[oi++] = *p++;
        }
    }
    out[oi] = '\0';
}

/* Resolves the session root (or entity root fallback) for PAL-mode
 * commands that need absolute paths to switches.txt/variables.txt.
 * Walks up from g_pkg_dir looking for a sessions/<id>/ ancestor.
 * Falls back to the entity root (parent of event_pkg) for non-session
 * entities under pals/ — per A6 in the handoff doc. Writes the result
 * to `out`, returns 1 on success, 0 on failure. */
static int resolve_session_root(char *out, size_t outsz) {
    /* First: entity root = parent of g_pkg_dir (strip "event_pkg") */
    char entity_root[PATH_BUF];
    char *last_slash = strrchr(g_pkg_dir, '/');
    if (last_slash && strncmp(last_slash + 1, "event_pkg", 9) == 0) {
        size_t len = (size_t)(last_slash - g_pkg_dir);
        if (len > 0 && len < sizeof(entity_root) - 1) {
            memcpy(entity_root, g_pkg_dir, len);
            entity_root[len] = '\0';
        } else {
            snprintf(entity_root, sizeof(entity_root), "%s", g_pkg_dir);
        }
    } else {
        snprintf(entity_root, sizeof(entity_root), "%s", g_pkg_dir);
    }
    /* Walk up from entity_root looking for sessions/<id>/ */
    char walk[PATH_BUF];
    snprintf(walk, sizeof(walk), "%s", entity_root);
    while (walk[0] && strcmp(walk, "/") != 0) {
        char *bs = strrchr(walk, '/');
        if (!bs || bs == walk) break;
        /* Check if parent of walk is "sessions" */
        char parent[PATH_BUF];
        size_t plen = (size_t)(bs - walk);
        if (plen >= sizeof(parent)) break;
        memcpy(parent, walk, plen);
        parent[plen] = '\0';
        char *pp = strrchr(parent, '/');
        if (pp) {
            if (strcmp(pp + 1, "sessions") == 0) {
                /* walk IS the session dir (parent/sessions/<id>) */
                snprintf(out, outsz, "%s", walk);
                return 1;
            }
        } else if (strcmp(parent, "sessions") == 0) {
            snprintf(out, outsz, "%s", walk);
            return 1;
        }
        *bs = '\0';
    }
    /* Fallback: use entity root (per A6 - non-session entities get
     * per-entity switches/variables, an acceptable degradation) */
    snprintf(out, outsz, "%s", entity_root);
    return 1;
}

/* Real compile pass, ported line-for-line from the shell's own old
 * compile_page() (itself ported from ez_menu_input.c originally) -
 * event.pal is ALWAYS fully regenerated from event.ir.pdl, never
 * hand-patched, matching event-ez's own "visual compiler" semantics.
 *
 * TASK 3 (2026-08-26): Two-pass compilation with IfFrame nesting stack.
 * Pass 1 reads all IR nodes into an array. Pass 2 generates PAL with
 * label resolution for if/else/end blocks. This is the deliberate,
 * documented exception to the registry-driven approach — conditional
 * branching requires real compiler work (block structure, forward
 * labels), not string template expansion. */
#define MAX_IR_NODES 128
#define MAX_IF_NEST 16
#define MAX_LOOP_NEST 16
typedef struct {
    char type[48];
    int id;
    char keys[MAX_FIELDS][32];
    char vals[MAX_FIELDS][256];
    int n_params;
} IrNode;
typedef struct {
    char end_label[32];
    char else_label[32];
    int has_else;
} IfFrame;
typedef struct {
    char start_label[32];
    char end_label[32];
} LoopFrame;
static void compile_page(int page_idx) {
    char pd[PATH_BUF]; page_dir(pd, sizeof(pd), page_idx);
    char ir_path[PATH_BUF]; snprintf(ir_path, sizeof(ir_path), "%s/event.ir.pdl", pd);
    char pal_path[PATH_BUF]; snprintf(pal_path, sizeof(pal_path), "%s/event.pal", pd);

    /* Pass 1: Read all IR nodes into array */
    IrNode nodes[MAX_IR_NODES];
    int n_nodes = 0;
    FILE *irf = fopen(ir_path, "r");
    if (irf) {
        char line[512];
        while (fgets(line, sizeof(line), irf) && n_nodes < MAX_IR_NODES) {
            if (strncmp(line, "NODE", 4) != 0) continue;
            IrNode *nd = &nodes[n_nodes];
            nd->n_params = 0;
            char *tp = strstr(line, "type=");
            if (!tp) continue;
            char *t = tp + 5, *sp = strchr(t, ' ');
            char *pipe = strchr(t, '|');
            size_t len = sp ? (size_t)(sp - t) : (pipe ? (size_t)(pipe - t) : strlen(t));
            if (len >= sizeof(nd->type)) len = sizeof(nd->type) - 1;
            memcpy(nd->type, t, len); nd->type[len] = '\0';
            char *idp = strstr(line, "id=");
            nd->id = idp ? atoi(idp + 3) : 1;
            char *first_bar = strchr(line, '|');
            char *second_bar = first_bar ? strchr(first_bar + 1, '|') : NULL;
            if (second_bar) {
                char *pp = second_bar + 1;
                while (*pp == ' ') pp++;
                pp[strcspn(pp, "\r\n")] = '\0';
                parse_params(pp, nd->keys, nd->vals, &nd->n_params);
            }
            n_nodes++;
        }
        fclose(irf);
    }

    /* Pass 2: Generate PAL with label resolution */
    FILE *pf = fopen(pal_path, "w");
    if (!pf) return;
    fprintf(pf, "# event.pal - real prisc+x opcodes, COMPILED from event.ir.pdl by khtpm_events_hq_manager.c\n");
    fprintf(pf, "# pkg=%s page=%s - regenerated fresh on every command save\n", g_entity_label, g_pages[page_idx]);

    IfFrame if_stack[MAX_IF_NEST];
    int if_top = 0;
    LoopFrame loop_stack[MAX_LOOP_NEST];
    int loop_top = 0;
    int label_counter = 0;

    for (int ni = 0; ni < n_nodes; ni++) {
        IrNode *nd = &nodes[ni];

        if (strcmp(nd->type, "if") == 0) {
            if (if_top >= MAX_IF_NEST) continue;
            label_counter++;
            IfFrame *fr = &if_stack[if_top];
            snprintf(fr->end_label, sizeof(fr->end_label), "_endif_%d", label_counter);
            snprintf(fr->else_label, sizeof(fr->else_label), "_else_%d", label_counter);
            fr->has_else = 0;
            if_top++;
            /* Evaluate condition: read switch/variable, compare, branch */
            char state_dir[PATH_BUF];
            resolve_session_root(state_dir, sizeof(state_dir));
            char switch_name[128] = "", compare[32] = "";
            for (int pi = 0; pi < nd->n_params; pi++) {
                if (strcmp(nd->keys[pi], "switch_name") == 0) snprintf(switch_name, sizeof(switch_name), "%s", nd->vals[pi]);
                else if (strcmp(nd->keys[pi], "compare") == 0) snprintf(compare, sizeof(compare), "%s", nd->vals[pi]);
            }
            if (switch_name[0]) {
                fprintf(pf, "li x15, 6\n");
                fprintf(pf, "ecall \"%s/switches.txt\" \"%s\"\n", state_dir, switch_name);
                fprintf(pf, "li x2, %s\n", strcmp(compare, "on") == 0 ? "1" : "0");
                fprintf(pf, "bne x12, x2, %s\n", fr->else_label);
            }
            continue;
        }
        if (strcmp(nd->type, "else") == 0) {
            if (if_top > 0) {
                IfFrame *fr = &if_stack[if_top - 1];
                fprintf(pf, "j %s\n", fr->end_label);
                fprintf(pf, "%s:\n", fr->else_label);
                fr->has_else = 1;
            }
            continue;
        }
        if (strcmp(nd->type, "end") == 0) {
            if (if_top > 0) {
                if_top--;
                IfFrame *fr = &if_stack[if_top];
                if (!fr->has_else) fprintf(pf, "%s:\n", fr->else_label);
                fprintf(pf, "%s:\n", fr->end_label);
            }
            continue;
        }
        /* Loop / Break Loop / Repeat Above - tier-3 structural markers,
         * same deliberate exception as if/else/end above. Ordinary nodes
         * between them ALWAYS emit (skip_depth is gone); these only ADD
         * labels + jumps. RPG Maker semantics:
         *   _loop_N:         <- "loop"
         *     <body emits in IR order>
         *   j _loop_N        <- "repeat_above" (backward = the loop)
         *   _loop_end_N:     <- emitted right after, the ONLY break target
         * A "break_loop" inside the body emits `j _loop_end_N` (forward by
         * name - VM resolves all labels post-parse, so forward/backward
         * both work). Shared label_counter with if/else/end guarantees
         * global uniqueness; prefixes differ so no collision either way. */
        if (strcmp(nd->type, "loop") == 0) {
            if (loop_top >= MAX_LOOP_NEST) continue;
            label_counter++;
            LoopFrame *lf = &loop_stack[loop_top];
            snprintf(lf->start_label, sizeof(lf->start_label), "_loop_%d", label_counter);
            snprintf(lf->end_label, sizeof(lf->end_label), "_loop_end_%d", label_counter);
            loop_top++;
            fprintf(pf, "%s:\n", lf->start_label);
            continue;
        }
        if (strcmp(nd->type, "break_loop") == 0) {
            if (loop_top > 0) {
                LoopFrame *lf = &loop_stack[loop_top - 1];
                fprintf(pf, "j %s\n", lf->end_label);
            }
            continue;
        }
        if (strcmp(nd->type, "repeat_above") == 0) {
            if (loop_top > 0) {
                LoopFrame *lf = &loop_stack[loop_top - 1];
                fprintf(pf, "j %s\n", lf->start_label);
                fprintf(pf, "%s:\n", lf->end_label);
                loop_top--;
            }
            continue;
        }
        /* REAL, NEW 2026-08-29 - the remaining real Flow Control commands,
         * same "tier-3 structural marker" shape as if/else/end/loop/
         * break_loop/repeat_above just above - genuinely small additions,
         * NOT new VM work: prisc+x already has real OP_J/OP_HALT/Label
         * support (see prisc+x.c's own OpBase enum + Label struct),
         * Conditional Branch and Loop already prove the pattern works.
         * The gap-analysis doc that framed all of Flow Control as
         * "needs real VM support" was written before this file's own
         * if/else/end/loop code existed to check against - corrected
         * here via direct reading, not guessed. */
        if (strcmp(nd->type, "comment") == 0) {
            /* Real no-op - a Comment is documentation for the event's
             * own author, never emits any real instruction. */
            continue;
        }
        if (strcmp(nd->type, "exit_event") == 0) {
            /* Real RPG Maker MV semantics: stops executing the CURRENT
             * event immediately, every remaining command in the page is
             * skipped. Each page compiles to its own standalone .pal run
             * per trigger, so a real `halt` here achieves exactly that -
             * no new opcode needed, prisc+x already has OP_HALT. */
            fprintf(pf, "halt\n");
            continue;
        }
        if (strcmp(nd->type, "label") == 0) {
            /* Real, user-named label - "user_" prefix keeps it from ever
             * colliding with this compiler's own internal _endif_N/
             * _loop_N/_else_N labels (which all start with "_"), no
             * separate collision-tracking needed. Real label text comes
             * from the node's own "name" field (Add-Command picker's
             * field1); sanitize to the same safe charset labels/idents
             * use elsewhere in this codebase (alnum + underscore) so a
             * stray space/symbol in a user's label name can never
             * corrupt the compiled .pal text. */
            char raw[64] = "";
            for (int pi = 0; pi < nd->n_params; pi++) if (strcmp(nd->keys[pi], "name") == 0) snprintf(raw, sizeof(raw), "%s", nd->vals[pi]);
            char safe[64]; int sn = 0;
            for (int ci = 0; raw[ci] && sn < (int)sizeof(safe) - 1; ci++) {
                char c = raw[ci];
                safe[sn++] = (isalnum((unsigned char)c) || c == '_') ? c : '_';
            }
            safe[sn] = '\0';
            if (safe[0]) fprintf(pf, "user_%s:\n", safe);
            continue;
        }
        if (strcmp(nd->type, "jump_to_label") == 0) {
            char raw[64] = "";
            for (int pi = 0; pi < nd->n_params; pi++) if (strcmp(nd->keys[pi], "name") == 0) snprintf(raw, sizeof(raw), "%s", nd->vals[pi]);
            char safe[64]; int sn = 0;
            for (int ci = 0; raw[ci] && sn < (int)sizeof(safe) - 1; ci++) {
                char c = raw[ci];
                safe[sn++] = (isalnum((unsigned char)c) || c == '_') ? c : '_';
            }
            safe[sn] = '\0';
            if (safe[0]) fprintf(pf, "j user_%s\n", safe);
            continue;
        }
        /* Normal registry-driven compilation (existing code) */
        CommandDef *def = find_command_def(nd->type);
        char keys[MAX_FIELDS][32], vals[MAX_FIELDS][PATH_BUF]; int n = nd->n_params;
        for (int pi = 0; pi < n; pi++) {
            snprintf(keys[pi], sizeof(keys[0]), "%s", nd->keys[pi]);
            snprintf(vals[pi], sizeof(vals[0]), "%s", nd->vals[pi]);
        }
        if (def && def->n_pal > 0) {
            char state_dir[PATH_BUF];
            resolve_session_root(state_dir, sizeof(state_dir));
            if (n < MAX_FIELDS) {
                snprintf(keys[n], sizeof(keys[0]), "STATE_DIR");
                snprintf(vals[n], sizeof(vals[0]), "%s", state_dir);
                n++;
            }
            for (int pi = 0; pi < def->n_pal; pi++) {
                char expanded[PATH_BUF];
                expand_template(def->pal_lines[pi], keys, vals, n, expanded, sizeof(expanded));
                fprintf(pf, "%s\n", expanded);
            }
        } else {
            char wrapper_path[PATH_BUF];
            snprintf(wrapper_path, sizeof(wrapper_path), "%s/cmd_%d.sh", pd, nd->id);
            FILE *wf = fopen(wrapper_path, "w");
            if (wf) {
                fprintf(wf, "#!/bin/sh\n");
                fprintf(wf, "cd \"$(dirname \"$0\")/../../..\" || exit 1\n");
                /* REAL, NEW 2026-09-21 (item-2 vertical slice: a robot/
                 * puzzle-piece entity's own event_pkg needs to act on the
                 * HOST entity whose Inventory it was run from, not on
                 * itself - ENT was always derived purely from cmd_N.sh's
                 * own on-disk path (3 levels up from event_pkg/pages/
                 * page_N/), so an event physically living inside
                 * <host>/inventory/<robot>/event_pkg/ could only ever
                 * target the robot's own dir, never the host. Opt-in
                 * override, zero behavior change when unset - every
                 * already-compiled AND every future-compiled event_pkg
                 * with no caller setting this env var resolves ENT
                 * exactly as before. See khtpm_core_render.c's
                 * kh_open_cli_io_context_menu() is_ent dispatch, which
                 * sets this for a robot's METHOD row run from another
                 * entity's Inventory right-click. */
                fprintf(wf, "ENT=\"${MUCHI_TARGET_ENT:-$PWD}\"\n");
                fprintf(wf, "D=\"$ENT\"\n");
                fprintf(wf, "while [ \"$D\" != \"/\" ] && [ ! -d \"$D/xyzfs\" ]; do D=\"$(dirname \"$D\")\"; done\n");
                if (def) {
                    char expanded[PATH_BUF];
                    expand_template(def->tmpl, keys, vals, n, expanded, sizeof(expanded));
                    fprintf(wf, "%s\n", expanded);
                }
                fclose(wf);
                chmod(wrapper_path, 0755);
            }
            fprintf(pf, "exec cmd_%d.sh\n", nd->id);
        }
    }
    fprintf(pf, "halt\n");
    fclose(pf);
}

/* REAL, NEW (2026-08-28, HARNESS-AUTHORING-GUIDE.md §3a-proof3 +
 * §3a-switchvals; Visual Scripting task #2, approved in
 * COMMON-EVENTS-MANAGER-HANDOFF.md after the db-hq wrap-up gate):
 * SCRATCHBLOCK publication - scans the freshly-compiled event.pal
 * (compile_page() ALWAYS runs immediately before publish_page_state(),
 * see the append:/edit: handlers) for the exact instruction shape
 * Control Switch compiles to via the registry
 * (event_commands.registry.pdl):
 *     li x15, 7
 *     li x12, <V>
 *     ecall "{STATE_DIR}/switches.txt" "{key}"
 * and emits one "SCRATCHBLOCK|<key>|<ON|OFF>" row per match, so the
 * renderer's Scratch view can render real, labeled, bordered blocks
 * instead of the static "coming soon" stub. §3a-proof3 established this
 * mechanical instruction-shape-to-meaning matching as the real house
 * principle (how the harness proofs recognize compiled conditional and
 * loop shapes); §3a-switchvals fixes <V> as the integer 1/0 (ON/OFF
 * only exist at the picker layer, never at storage) - that is exactly
 * the ON/OFF mapping published here. Deliberately NOT keyed off the IR
 * type row: a hand-written PAL using the same opcode shape gets the same
 * visual block regardless of how it was authored. Purely additive - the
 * renderer's existing page.state.txt parsing is strncmp-based and
 * ignores unknown prefixes, so pre-patch renderers are unaffected. */
static int line_li_reg_num(const char *line, const char *reg, int *num) {
    char got[8] = "";
    if (sscanf(line, "li %7s %d", got, num) != 2) return 0;
    return strncmp(got, reg, 3) == 0;
}

static int ends_with_switches_path(const char *p) {
    static const char *suffix = "switches.txt";
    size_t n = strlen(p), sn = strlen(suffix);
    if (n < sn) return 0;
    return strcmp(p + n - sn, suffix) == 0;
}

static void publish_scratch_blocks(FILE *wf, const char *pd) {
    char pal_path[PATH_BUF];
    snprintf(pal_path, sizeof(pal_path), "%s/event.pal", pd);
    FILE *pf = fopen(pal_path, "r");
    if (!pf) return;
    char line[512];
    int num = 0;
    int state = 0; /* 0=idle, 1=saw "li x15, 7", 2=saw "li x12, <V>" */
    int val = 0;   /* the li x12 switch value (1=ON, 0=OFF, §3a-switchvals) */
    while (fgets(line, sizeof(line), pf)) {
        if (state == 0) {
            if (line_li_reg_num(line, "x15", &num) && num == 7) state = 1;
        } else if (state == 1) {
            if (line_li_reg_num(line, "x15", &num) && num == 7) continue;
            if (line_li_reg_num(line, "x12", &num) && (num == 0 || num == 1)) {
                val = num;
                state = 2;
            } else {
                state = 0;
            }
        } else {
            char path[512] = "", key[256] = "";
            if (sscanf(line, "ecall \"%511[^\"]\" \"%255[^\"]\"", path, key) == 2
                    && key[0] && ends_with_switches_path(path)) {
                fprintf(wf, "SCRATCHBLOCK|%s|%s\n", key, val ? "ON" : "OFF");
                state = 0;
            } else if (line_li_reg_num(line, "x15", &num) && num == 7) {
                state = 1;
            } else {
                state = 0;
            }
        }
    }

    /* VS task #2 follow-up (2026-08-28) - Change Gold / exec-shim blocks.
     * TEMPLATE commands compile to `exec cmd_N.sh` wrappers (not the switch
     * opcode shape above), so their blocks come from the shim itself: take
     * the op basename + first quoted arg, publish SCRATCHBLOCK|<op>|<arg>.
     * Switches keep |ON|OFF; these carry the real value (change_gold -> 10,
     * take_gold -> -10). Same pseudo-format, zero parser impact. */
    rewind(pf);
    char sl[512];
    while (fgets(line, sizeof(line), pf)) {
        char shim[80];
        if (sscanf(line, "exec cmd_%79[0-9_].sh", shim) != 1) continue;
        char shim_path[PATH_BUF];
        snprintf(shim_path, sizeof(shim_path), "%s/cmd_%s.sh", pd, shim);
        FILE *sf = fopen(shim_path, "r");
        if (!sf) continue;
        while (fgets(sl, sizeof(sl), sf)) {
            if (strncmp(sl, "exec ", 5) != 0) continue;
            char *p = sl + 5;
            while (*p == ' ') p++;
            char *op = p;
            while (*op && *op != ' ') op++;
            char opb[128];
            snprintf(opb, sizeof(opb), "%.*s", (int)(op - p), p);
            char *slash = strrchr(opb, '/');
            char *base = slash ? slash + 1 : opb;
            if (strncmp(base, "mr_", 3) == 0) base += 3;
            char *dot = strstr(base, ".+x");
            if (dot) *dot = '\0';
            char status[64] = "OK";
            char *q1 = strchr(op + 1, '\'');
            if (q1) {
                char *q2 = strchr(q1 + 1, '\'');
                if (q2 && q2 > q1 + 1) {
                    int n = (int)(q2 - q1 - 1);
                    if (n < (int)sizeof(status)) {
                        memcpy(status, q1 + 1, n);
                        status[n] = '\0';
                    }
                }
            }
            if (*base) fprintf(wf, "SCRATCHBLOCK|%s|%s\n", base, status);
            break;
        }
        fclose(sf);
    }
    fclose(pf);
}

/* Publishes the currently-selected page's trigger + switch + command list.
 * Format: first line "TRIGGER|<value>", second line "SWITCH|<value>" (if set),
 * then one "CMD|<id>|<type>|<params>" line per command, then one
 * "SCRATCHBLOCK|<key>|<ON|OFF>" line per Control Switch found in the
 * compiled event.pal (see publish_scratch_blocks()) - simple enough for
 * the shell to parse without a real structured-data library, matching this
 * house's existing plain-pipe-delimited convention elsewhere. */
static void publish_page_state(void) {
    char pd[PATH_BUF]; page_dir(pd, sizeof(pd), g_current_page);

    char trigger[64] = "(unset)";
    char switch_name[128] = "";  /* empty string means not configured */
    char cpath[PATH_BUF]; snprintf(cpath, sizeof(cpath), "%s/condition.pdl", pd);
    FILE *cf = fopen(cpath, "r");
    if (cf) {
        char line[512];
        while (fgets(line, sizeof(line), cf)) {
            if (strncmp(line, "COND", 4) != 0) continue;
            char *pipe1 = strchr(line, '|');
            if (!pipe1) continue;
            char *pipe2 = strchr(pipe1 + 1, '|');
            if (!pipe2) continue;

            /* Extract key (between first two pipes) */
            char key[64] = "";
            sscanf(pipe1 + 1, "%[^|]", key);

            /* Extract value (after second pipe) */
            char val[128];
            snprintf(val, sizeof(val), "%s", pipe2 + 1);
            char *nl = strpbrk(val, "\r\n"); if (nl) *nl = '\0';
            char *s = val; while (*s == ' ') s++;

            if (strstr(key, "trigger")) {
                snprintf(trigger, sizeof(trigger), "%s", s);
            } else if (strstr(key, "switch")) {
                snprintf(switch_name, sizeof(switch_name), "%s", s);
            }
        }
        fclose(cf);
    }

    char tmp[PATH_BUF];
    snprintf(tmp, sizeof(tmp), "%s.tmp", g_page_state_path);
    FILE *wf = fopen(tmp, "w");
    if (!wf) return;
    fprintf(wf, "TRIGGER|%s\n", trigger);
    if (switch_name[0]) {
        fprintf(wf, "SWITCH|%s\n", switch_name);
    }

    char ir_path[PATH_BUF]; snprintf(ir_path, sizeof(ir_path), "%s/event.ir.pdl", pd);
    FILE *irf = fopen(ir_path, "r");
    if (irf) {
        char line[512];
        while (fgets(line, sizeof(line), irf)) {
            if (strncmp(line, "NODE", 4) != 0) continue;
            char *tp = strstr(line, "type=");
            if (!tp) continue;
            char type_buf[32] = "";
            char *t = tp + 5, *sp = strchr(t, ' ');
            char *pipe = strchr(t, '|');
            size_t len = sp ? (size_t)(sp - t) : (pipe ? (size_t)(pipe - t) : strlen(t));
            if (len >= sizeof(type_buf)) len = sizeof(type_buf) - 1;
            memcpy(type_buf, t, len); type_buf[len] = '\0';
            char *idp = strstr(line, "id=");
            int id = idp ? atoi(idp + 3) : 0;
            /* REAL BUG FIX (2026-08-26, found live via Task 7 - command
             * descriptions came out with every value "(empty)"): a NODE
             * line ("NODE | id=N type=T | params") has exactly TWO pipes
             * total. `pipe` (found above, searching from just after
             * "type=") already lands on the SECOND one, the real
             * delimiter before params. This used to search for a THIRD
             * pipe after that (pipe2 = strchr(pipe+1,'|')), which never
             * exists in a real NODE line, so `params` was unconditionally
             * empty for every single command that was ever published -
             * a real, pre-existing bug nothing had surfaced/looked at the
             * actual value of before now. */
            char params[512] = "";
            if (pipe) {
                const char *ps = pipe + 1;
                while (*ps == ' ') ps++;
                snprintf(params, sizeof(params), "%s", ps);
                params[strcspn(params, "\r\n")] = '\0';
                /* REAL BUG FIX (2026-08-26, Task 7): convert old space-separated
                 * params format from event.ir.pdl to new pipe-separated format that
                 * the render code expects. Without this, multi-param commands (like
                 * show_choices with choices and default) get all fields concatenated
                 * into field1 with field2 staying empty. */
                char converted[512] = "";
                convert_params_to_new_format(params, type_buf, converted, sizeof(converted));
                if (converted[0]) snprintf(params, sizeof(params), "%s", converted);
            }
            fprintf(wf, "CMD|%d|%s|%s\n", id, type_buf, params);
        }
        fclose(irf);
    }

    /* SCRATCHBLOCK rows (Visual Scripting task #2, see
     * publish_scratch_blocks() above): appended after the CMD list,
     * purely additive - new prefix, ignored by pre-patch renderers. */
    publish_scratch_blocks(wf, pd);

    fclose(wf);
    rename(tmp, g_page_state_path);
}

static void handle_new_page_request(void) {
    /* Create a new page directory with the next available page number.
     * Matches event-ez's format: pages/page_N/ with condition.pdl and event.ir.pdl. */
    char pages_root[PATH_BUF];
    snprintf(pages_root, sizeof(pages_root), "%s/pages", g_pkg_dir);
    if (access(pages_root, F_OK) != 0) mkdir(pages_root, 0755);

    /* Find the next available page number */
    int next_page_num = 1;
    DIR *d = opendir(pages_root);
    if (d) {
        struct dirent *de;
        while ((de = readdir(d))) {
            if (de->d_name[0] == '.') continue;
            if (strncmp(de->d_name, "page_", 5) != 0) continue;
            int num = atoi(de->d_name + 5);
            if (num >= next_page_num) next_page_num = num + 1;
        }
        closedir(d);
    }

    /* Create the new page directory */
    char new_page_dir[PATH_BUF];
    snprintf(new_page_dir, sizeof(new_page_dir), "%s/page_%d", pages_root, next_page_num);
    if (mkdir(new_page_dir, 0755) != 0) return;

    /* Create condition.pdl with default trigger. REAL FIX (2026-08-25,
     * found verifying H6 live): must be "on-click" (hyphen), NOT
     * "on_click" (underscore) - play_event.sh's own default TRIGGER and
     * every real pre-existing page (e.g. page_1 here) use the hyphenated
     * form with an EXACT string match (no normalization anywhere in the
     * runtime) - a page created with the underscore form is silently
     * unplayable via any trigger, forever, with no error. */
    char cond_path[PATH_BUF];
    snprintf(cond_path, sizeof(cond_path), "%s/condition.pdl", new_page_dir);
    FILE *cf = fopen(cond_path, "w");
    if (cf) {
        fprintf(cf, "SECTION      | KEY                | VALUE\n");
        fprintf(cf, "----------------------------------------\n");
        fprintf(cf, "META         | piece_id           | %s\n", g_entity_label);
        fprintf(cf, "COND         | trigger              | on-click\n");
        fclose(cf);
    }

    /* Create empty event.ir.pdl with header only */
    char ir_path[PATH_BUF];
    snprintf(ir_path, sizeof(ir_path), "%s/event.ir.pdl", new_page_dir);
    FILE *irf = fopen(ir_path, "w");
    if (irf) {
        fprintf(irf, "SECTION      | KEY                | VALUE\n");
        fprintf(irf, "----------------------------------------\n");
        fprintf(irf, "META         | piece_id           | %s\n", g_entity_label);
        fprintf(irf, "STATE        | source               | events-hq\n");
        fclose(irf);
    }

    /* Compile the empty page (generates empty event.pal) */
    compile_page(next_page_num - 1);

    /* REAL, NEW 2026-09-28 (EVENT-MODULARITY-AND-BUILD-SPEED.md §1,
     * "automatic, both directions" - resolved direct instruction):
     * every new page also materializes as a real 🎬️/⚙️ nested inside
     * this entity's OWN inventory/, no explicit export step. Same
     * entity_dir derivation as the "play" handler above (strip trailing
     * /event_pkg off g_pkg_dir). Backgrounded + best-effort: a failure
     * here must never block page creation/compile, which already
     * succeeded above - same fire-and-forget shape as play_event.sh's
     * own system() call. */
    {
        char entity_dir[PATH_BUF];
        char *last_slash = strrchr(g_pkg_dir, '/');
        if (last_slash && strncmp(last_slash + 1, "event_pkg", 9) == 0) {
            size_t len = (size_t)(last_slash - g_pkg_dir);
            if (len > 0 && len < sizeof(entity_dir) - 1) {
                memcpy(entity_dir, g_pkg_dir, len);
                entity_dir[len] = '\0';
            } else {
                snprintf(entity_dir, sizeof(entity_dir), "%s", g_pkg_dir);
            }
        } else {
            snprintf(entity_dir, sizeof(entity_dir), "%s", g_pkg_dir);
        }
        char cmd[PATH_BUF * 3];
        snprintf(cmd, sizeof(cmd),
                 "sh -c 'exec sh \"%s/&.widgits/events-hq/ops/event_auto_clacker.sh\" \"%s\" \"page_%d\" \"%s\"' >/dev/null 2>&1 &",
                 g_house_root, entity_dir, next_page_num, g_house_root);
        system(cmd);
    }
}

/* Growing buffer for the edit:/delete: rewrites below. These used a fixed
 * char[8192]; any event.ir.pdl longer than that was silently cut off at 8,164
 * bytes on the first edit or delete (reproduced 2026-10-15 on a 110-row copy:
 * 29 rows lost; one real file, a tsots map event, is already 8,494 bytes).
 * Rows are copied forward untouched, so extra META rows (concept links) survive. */
static void ir_buf_add(char **buf, size_t *len, size_t *cap, const char *s, size_t n) {
    if (*len + n + 1 > *cap) {
        size_t nc = *cap ? *cap : 4096;
        while (nc < *len + n + 1) nc *= 2;
        char *nb = realloc(*buf, nc);
        if (!nb) return; /* out of memory: drop this row's copy rather than crash */
        *buf = nb; *cap = nc;
    }
    memcpy(*buf + *len, s, n);
    *len += n;
}

static void handle_action_request(void) {
    FILE *f = fopen(g_action_path, "r");
    if (!f) return;
    char line[600] = "";
    if (!fgets(line, sizeof(line), f)) { fclose(f); return; }
    fclose(f);
    line[strcspn(line, "\r\n")] = '\0';
    if (line[0] == '\0') return;

    /* "delete_page:<page_N>" (2026-10-21, blueprintz): remove one page folder. Refused (action cleared, nothing touched) when the name is not page_<digits>,
     * the folder does not exist, it is the ONLY page, or it holds anything but plain files (a page is condition.pdl, event.ir.pdl, event.pal, cmd_N.sh). */
    if (strncmp(line, "delete_page:", 12) == 0) {
        const char *nm = line + 12; int ok = strncmp(nm, "page_", 5) == 0 && nm[5] != '\0';
        for (const char *c = nm + 5; ok && *c; c++) if (*c < '0' || *c > '9') ok = 0;
        char dir[PATH_BUF]; snprintf(dir, sizeof(dir), "%s/pages/%s", g_pkg_dir, nm);
        struct stat dst;
        if (ok && g_n_pages > 1 && stat(dir, &dst) == 0 && S_ISDIR(dst.st_mode)) {
            int plain = 1; DIR *dd = opendir(dir); struct dirent *de;
            if (dd) { while ((de = readdir(dd))) { if (de->d_name[0] == '.') continue; char f[PATH_BUF]; snprintf(f, sizeof(f), "%s/%s", dir, de->d_name); struct stat fs; if (lstat(f, &fs) != 0 || !S_ISREG(fs.st_mode)) plain = 0; } closedir(dd); }
            if (plain && (dd = opendir(dir))) {
                while ((de = readdir(dd))) { if (de->d_name[0] == '.') continue; char f[PATH_BUF]; snprintf(f, sizeof(f), "%s/%s", dir, de->d_name); unlink(f); }
                closedir(dd); rmdir(dir);
                g_current_page = 0; publish_pages(); publish_page_state();
            }
        }
        FILE *cw = fopen(g_action_path, "w");
        if (cw) fclose(cw);
        return;
    }

    if (strncmp(line, "new_page", 8) == 0) {
        handle_new_page_request();
        FILE *cw = fopen(g_action_path, "w");
        if (cw) fclose(cw);
        return;
    }

    /* Handle trigger update: "trigger:<new_trigger_value>"
     * Task H7 (2026-08-25) - events-hq trigger/condition editing */
    if (strncmp(line, "trigger:", 8) == 0) {
        char pd[PATH_BUF]; page_dir(pd, sizeof(pd), g_current_page);
        char cpath[PATH_BUF]; snprintf(cpath, sizeof(cpath), "%s/condition.pdl", pd);

        char new_trigger[64];
        snprintf(new_trigger, sizeof(new_trigger), "%s", line + 8);
        new_trigger[strcspn(new_trigger, "\r\n")] = '\0';

        FILE *cf = fopen(cpath, "r");
        char old_content[2048] = "";
        if (cf) {
            char lbuf[512];
            while (fgets(lbuf, sizeof(lbuf), cf)) {
                /* REAL BUG FIX (2026-08-27, found live) - this used to
                 * skip EVERY "COND" line unconditionally, silently
                 * wiping the switch-name COND line (added same day)
                 * every time the trigger was updated, and vice versa in
                 * the switch: handler below. Only skip the line THIS
                 * handler owns ("COND | trigger | ..."), preserve any
                 * other COND line (e.g. "COND | switch | ...")
                 * unchanged - confirmed live: setting trigger no longer
                 * destroys an already-set switch name. */
                if (strncmp(lbuf, "COND", 4) == 0 && strstr(lbuf, "| trigger |")) continue;
                strncat(old_content, lbuf, sizeof(old_content) - strlen(old_content) - 1);
            }
            fclose(cf);
        }

        FILE *wf = fopen(cpath, "w");
        if (wf) {
            fprintf(wf, "%s", old_content);
            fprintf(wf, "COND | trigger | %s\n", new_trigger);
            fclose(wf);
        }

        publish_page_state();
        FILE *cw = fopen(g_action_path, "w");
        if (cw) fclose(cw);
        return;
    }

    /* Handle switch name update: "switch:<new_switch_name>"
     * For Autorun/Parallel common events, stores the real switch name to watch */
    if (strncmp(line, "switch:", 7) == 0) {
        char pd[PATH_BUF]; page_dir(pd, sizeof(pd), g_current_page);
        char cpath[PATH_BUF]; snprintf(cpath, sizeof(cpath), "%s/condition.pdl", pd);

        char new_switch[128];
        snprintf(new_switch, sizeof(new_switch), "%s", line + 7);
        new_switch[strcspn(new_switch, "\r\n")] = '\0';

        FILE *cf = fopen(cpath, "r");
        char old_content[2048] = "";
        if (cf) {
            char lbuf[512];
            while (fgets(lbuf, sizeof(lbuf), cf)) {
                /* REAL BUG FIX (2026-08-27) - see the trigger: handler's
                 * own comment above, same real bug, same fix: only skip
                 * this handler's own COND line, preserve the trigger's. */
                if (strncmp(lbuf, "COND", 4) == 0 && strstr(lbuf, "| switch |")) continue;
                strncat(old_content, lbuf, sizeof(old_content) - strlen(old_content) - 1);
            }
            fclose(cf);
        }

        FILE *wf = fopen(cpath, "w");
        if (wf) {
            fprintf(wf, "%s", old_content);
            fprintf(wf, "COND | switch | %s\n", new_switch);
            fclose(wf);
        }

        publish_page_state();
        FILE *cw = fopen(g_action_path, "w");
        if (cw) fclose(cw);
        return;
    }

    /* Handle play action - run the current event using play_event.sh.
     * Task H8: Play button in events-hq footer (2026-08-25) */
    if (strncmp(line, "play", 4) == 0) {
        /* play_event.sh expects the ENTITY directory (parent of event_pkg),
         * not the event_pkg directory itself. Get the parent directory. */
        char entity_dir[PATH_BUF];
        char *last_slash = strrchr(g_pkg_dir, '/');
        if (last_slash && strncmp(last_slash + 1, "event_pkg", 9) == 0) {
            size_t len = (size_t)(last_slash - g_pkg_dir);
            if (len > 0 && len < sizeof(entity_dir) - 1) {
                memcpy(entity_dir, g_pkg_dir, len);
                entity_dir[len] = '\0';
            } else {
                snprintf(entity_dir, sizeof(entity_dir), "%s", g_pkg_dir);
            }
        } else {
            snprintf(entity_dir, sizeof(entity_dir), "%s", g_pkg_dir);
        }

        /* REAL FIX 2026-08-29 ("mr was just one project using events
         * (probably the first) but it doesn't own events"): play_event.sh
         * moved from _.monads/_.muchi-pet/ops/ (muchi-pet's own project
         * dir - false ownership, every entity/project uses Play, not just
         * muchi-pet) to this manager's own events-hq/ops/ dir, right next
         * to the manager that already drives every entity's event
         * compilation. */
        char cmd[PATH_BUF * 2];
        snprintf(cmd, sizeof(cmd), "sh -c 'exec sh \"%s/&.widgits/events-hq/ops/play_event.sh\" \"%s\"' >/dev/null 2>&1 &",
                 g_house_root, entity_dir);
        system(cmd);
        FILE *cw = fopen(g_action_path, "w");
        if (cw) fclose(cw);
        return;
    }

    /* Task 7 (2026-08-26, direct instruction: command rows need to be
     * real, editable, not just data-driven-added) - "edit:<id>|<type>|
     * <params_line>" rewrites the matching NODE line's type+params in
     * place (id and position both preserved - only append: knows how to
     * compute a next_id; editing never needs one), same real recompile
     * afterward as append:. */
    if (strncmp(line, "edit:", 5) == 0) {
        char *rest = line + 5;
        char *bar1 = strchr(rest, '|');
        if (!bar1) return;
        int edit_id = atoi(rest);
        char *type_start = bar1 + 1;
        char *bar2 = strchr(type_start, '|');
        if (!bar2) return;
        char type[32]; size_t tlen = (size_t)(bar2 - type_start);
        if (tlen >= sizeof(type)) tlen = sizeof(type) - 1;
        memcpy(type, type_start, tlen); type[tlen] = '\0';
        const char *params_line = bar2 + 1;

        char pd[PATH_BUF]; page_dir(pd, sizeof(pd), g_current_page);
        char ir_path[PATH_BUF]; snprintf(ir_path, sizeof(ir_path), "%s/event.ir.pdl", pd);

        char *all = NULL; size_t all_len = 0, all_cap = 0;
        FILE *rf = fopen(ir_path, "r");
        if (rf) {
            char l[512];
            while (fgets(l, sizeof(l), rf)) {
                if (strncmp(l, "NODE", 4) == 0) {
                    char *idp = strstr(l, "id=");
                    int this_id = idp ? atoi(idp + 3) : -1;
                    if (this_id == edit_id) {
                        char newl[600];
                        snprintf(newl, sizeof(newl), "NODE         | id=%d type=%s | %s\n", edit_id, type, params_line);
                        size_t nl = strlen(newl);
                        ir_buf_add(&all, &all_len, &all_cap, newl, nl);
                        continue;
                    }
                }
                size_t ll = strlen(l);
                ir_buf_add(&all, &all_len, &all_cap, l, ll);
            }
            fclose(rf);
        }
        FILE *wf = fopen(ir_path, "w");
        if (wf) { if (all_len) fwrite(all, 1, all_len, wf); fclose(wf); }
        free(all);

        compile_page(g_current_page);
        publish_page_state();

        FILE *cw = fopen(g_action_path, "w");
        if (cw) fclose(cw);
        return;
    }

    /* REAL, NEW 2026-08-29 (direct instruction: "trigger able from
     * visual nav / index, as usual... just a nav for delete") -
     * "delete:<id>" removes the matching NODE line entirely. Same real
     * scan/rewrite shape as "edit:" just above (mirrored, not
     * reinvented) - the only difference is this one skips the matching
     * line instead of replacing it. */
    if (strncmp(line, "delete:", 7) == 0) {
        int del_id = atoi(line + 7);

        char pd[PATH_BUF]; page_dir(pd, sizeof(pd), g_current_page);
        char ir_path[PATH_BUF]; snprintf(ir_path, sizeof(ir_path), "%s/event.ir.pdl", pd);

        char *all = NULL; size_t all_len = 0, all_cap = 0;
        FILE *rf = fopen(ir_path, "r");
        if (rf) {
            char l[512];
            while (fgets(l, sizeof(l), rf)) {
                if (strncmp(l, "NODE", 4) == 0) {
                    char *idp = strstr(l, "id=");
                    int this_id = idp ? atoi(idp + 3) : -1;
                    if (this_id == del_id) continue; /* real delete: just don't copy this line forward */
                }
                size_t ll = strlen(l);
                ir_buf_add(&all, &all_len, &all_cap, l, ll);
            }
            fclose(rf);
        }
        FILE *wf = fopen(ir_path, "w");
        if (wf) { if (all_len) fwrite(all, 1, all_len, wf); fclose(wf); }
        free(all);

        compile_page(g_current_page);
        publish_page_state();

        FILE *cw = fopen(g_action_path, "w");
        if (cw) fclose(cw);
        return;
    }

    if (strncmp(line, "append:", 7) != 0) return;

    char *rest = line + 7;
    char *bar = strchr(rest, '|');
    if (!bar) return;
    char type[32]; size_t tlen = (size_t)(bar - rest);
    if (tlen >= sizeof(type)) tlen = sizeof(type) - 1;
    memcpy(type, rest, tlen); type[tlen] = '\0';
    const char *params_line = bar + 1;

    char pd[PATH_BUF]; page_dir(pd, sizeof(pd), g_current_page);
    char ir_path[PATH_BUF]; snprintf(ir_path, sizeof(ir_path), "%s/event.ir.pdl", pd);

    int next_id = 1;
    FILE *rf = fopen(ir_path, "r");
    if (rf) {
        char l[512];
        while (fgets(l, sizeof(l), rf)) if (strncmp(l, "NODE", 4) == 0) next_id++;
        fclose(rf);
    } else {
        FILE *hf = fopen(ir_path, "w");
        if (hf) {
            fprintf(hf, "SECTION      | KEY                | VALUE\n");
            fprintf(hf, "----------------------------------------\n");
            fprintf(hf, "META         | piece_id           | %s\n", g_entity_label);
            fprintf(hf, "STATE        | source               | events-hq\n");
            fclose(hf);
        }
    }
    FILE *af = fopen(ir_path, "a");
    if (af) {
        fprintf(af, "NODE         | id=%d type=%s | %s\n", next_id, type, params_line);
        fclose(af);
    }

    compile_page(g_current_page);
    publish_page_state();

    /* REAL, NEW 2026-09-28 (EVENT-MODULARITY-AND-BUILD-SPEED.md §1 tier
     * 3 - "all events go in here (in a page) as puzzle pieces, just for
     * logical continuity of drag and drop"): every appended command also
     * materializes as a real 🧩 nested inside its page's own ⚙️ item.
     * Same entity_dir derivation and same fire-and-forget shape as the
     * new_page hook above - never blocks the append, which already
     * succeeded. g_current_page is an INDEX into g_pages[] (its real
     * on-disk name), never assume/compute "page_N" from the index - see
     * page_dir()'s own g_pages[page_idx] lookup, a plain index+1
     * computation would be wrong the moment page numbering isn't
     * contiguous (e.g. after a page delete). */
    {
        char entity_dir[PATH_BUF];
        char *last_slash = strrchr(g_pkg_dir, '/');
        if (last_slash && strncmp(last_slash + 1, "event_pkg", 9) == 0) {
            size_t len = (size_t)(last_slash - g_pkg_dir);
            if (len > 0 && len < sizeof(entity_dir) - 1) {
                memcpy(entity_dir, g_pkg_dir, len);
                entity_dir[len] = '\0';
            } else {
                snprintf(entity_dir, sizeof(entity_dir), "%s", g_pkg_dir);
            }
        } else {
            snprintf(entity_dir, sizeof(entity_dir), "%s", g_pkg_dir);
        }
        char cmd[PATH_BUF * 3];
        snprintf(cmd, sizeof(cmd),
                 "sh -c 'exec sh \"%s/&.widgits/events-hq/ops/event_auto_puzzle.sh\" \"%s\" \"%s\" \"%d\" \"%s\"' >/dev/null 2>&1 &",
                 g_house_root, entity_dir, g_pages[g_current_page], next_id, g_house_root);
        system(cmd);
    }

    FILE *cw = fopen(g_action_path, "w");
    if (cw) fclose(cw);
}

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "khtpm_events_hq_manager: usage: <house_root> <pkg_dir> <entity_label>\n"); return 1; }
    snprintf(g_house_root, sizeof(g_house_root), "%s", argv[1]);
    snprintf(g_pkg_dir, sizeof(g_pkg_dir), "%s", argv[2]);
    snprintf(g_entity_label, sizeof(g_entity_label), "%s", argv[3]);

    snprintf(g_mgr_dir, sizeof(g_mgr_dir), "%s/.hq_manager", g_pkg_dir);
    if (access(g_mgr_dir, F_OK) != 0) mkdir(g_mgr_dir, 0755);
    snprintf(g_pages_state_path, sizeof(g_pages_state_path), "%s/pages.state.txt", g_mgr_dir);
    snprintf(g_selected_page_path, sizeof(g_selected_page_path), "%s/selected_page.txt", g_mgr_dir);
    snprintf(g_page_state_path, sizeof(g_page_state_path), "%s/page.state.txt", g_mgr_dir);
    snprintf(g_action_path, sizeof(g_action_path), "%s/action.txt", g_mgr_dir);

    FILE *w = fopen(g_action_path, "w"); /* start clean, no stale action */
    if (w) fclose(w);

    int last_page = -1;
    for (;;) {
        publish_pages();
        read_selected_page();
        if (g_current_page != last_page) {
            publish_page_state();
            last_page = g_current_page;
        }
        handle_action_request();
        usleep(400000);
    }
    return 0;
}
