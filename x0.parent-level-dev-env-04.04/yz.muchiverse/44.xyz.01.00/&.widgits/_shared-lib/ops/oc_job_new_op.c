/* oc_job_new_op (2026-12-15; drafted by opencode/subq-savant-1.4-free via job oc_job_new, judged by jobs/oc_job_new_judge.c, read by me; build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/oc_job_new_op.+x ops/oc_job_new_op.c): prints a free-worker job RECIPE (an oc_job_op recipe) to stdout.
 * Usage: oc_job_new_op <name> <machine debil|mac|jb> <task_file> <out_file> <judge_command> [input_path ...]
 * Exit 0 with the recipe, or exit 2 with nothing on stdout (message on stderr) on bad input. */
#include <stdio.h>
#include <string.h>

static const char *MODELS =
    "opencode/subq-savant-1.4-free,opencode/hy4-flash-free,opencode/seaglass-alpha-free,"
    "opencode/big-pickle,opencode/deepseek-v4.1-flash-free";

static const char *DEBIL_WORKER =
    "WORKER | tar cf - .|ssh -o BatchMode=yes -o ConnectTimeout=10 -o ServerAliveInterval=15 "
    "debil@10.0.0.16 \"R=/tmp/ocr_\\$\\$; rm -rf \\$R; mkdir -p \\$R; cd \\$R; tar xf -; "
    "perl -e 'alarm {timeout}; exec @ARGV' opencode run -m {model} --auto \\\"Read TASK.txt in "
    "the current directory and carry it out exactly. Create {out} in the current directory.\\\" "
    ">w.log 2>&1; tar cf - .; cd /tmp; rm -rf \\$R\"|tar xf -";

static const char *MAC_WORKER =
    "WORKER | tar cf - .|ssh -o BatchMode=yes -o ConnectTimeout=10 -o ServerAliveInterval=15 "
    "lfs.master@10.0.0.144 \"R=/tmp/ocr_\\$\\$; rm -rf \\$R; mkdir -p \\$R; cd \\$R; tar xf -; "
    "perl -e 'alarm {timeout}; exec @ARGV' ~/.opencode/bin/opencode run -m {model} --dir \\$R "
    "\\\"Read TASK.txt in the current directory and carry it out exactly. Create {out} in the "
    "current directory.\\\" >w.log 2>&1; COPYFILE_DISABLE=1 tar cf - .; cd /tmp; rm -rf "
    "\\$R\"|tar xf -";

/* JB (2026-12-19, hand addition): Linux, opencode 1.18.32 at ~/.opencode/bin, has --dir and --auto. Checked live: ssh ok, version printed, --dir and --auto listed in `run --help`. */
/* LOCAL (2026-12-20, owner "add it"): this machine, the kilo CLI (7.8.32; `kilo run -m kilo/... --auto`, checked live: it read TASK.txt and answered). The job runs in the scratch folder already, so no ssh and no copy. Models are the kilo free ones. */
static const char *LOCAL_MODELS = "kilo/kilo-auto/free,kilo/nvidia/nemotron-3-ultra-550b-a55b:free,kilo/openrouter/free";
static const char *LOCAL_WORKER =
    "WORKER | perl -e 'alarm {timeout}; exec @ARGV' kilo run -m {model} --auto "
    "\\\"Read TASK.txt in the current directory and carry it out exactly. Create {out} in the "
    "current directory.\\\" >w.log 2>&1";

static const char *JB_WORKER =
    "WORKER | tar cf - .|ssh -o BatchMode=yes -o ConnectTimeout=10 -o ServerAliveInterval=15 "
    "jb@10.0.0.187 \"R=/tmp/ocr_\\$\\$; rm -rf \\$R; mkdir -p \\$R; cd \\$R; tar xf -; "
    "perl -e 'alarm {timeout}; exec @ARGV' ~/.opencode/bin/opencode run -m {model} --dir \\$R --auto "
    "\\\"Read TASK.txt in the current directory and carry it out exactly. Create {out} in the "
    "current directory.\\\" >w.log 2>&1; tar cf - .; cd /tmp; rm -rf "
    "\\$R\"|tar xf -";

/* JBK (2026-12-20, owner: prefer jb kilo): the same as JB but the kilo CLI at ~/.kilo/bin/kilo (checked live: it wrote OUT.txt); kilo free models. */
static const char *JBK_WORKER =
    "WORKER | tar cf - .|ssh -o BatchMode=yes -o ConnectTimeout=10 -o ServerAliveInterval=15 "
    "jb@10.0.0.187 \"R=/tmp/ocr_\\$\\$; rm -rf \\$R; mkdir -p \\$R; cd \\$R; tar xf -; "
    "perl -e 'alarm {timeout}; exec @ARGV' ~/.kilo/bin/kilo run -m {model} --dir \\$R --auto "
    "\\\"Read TASK.txt in the current directory and carry it out exactly. Create {out} in the "
    "current directory.\\\" >w.log 2>&1; tar cf - .; cd /tmp; rm -rf "
    "\\$R\"|tar xf -";

static int name_ok(const char *s) {
    if (*s == '\0') return 0;
    for (; *s != '\0'; s++) {
        unsigned char c = (unsigned char)*s;
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '_' || c == '-'))
            return 0;
    }
    return 1;
}

static int path_bad(const char *s) {
    return strchr(s, '\'') != NULL || strstr(s, "..") != NULL;
}

int main(int argc, char **argv) {
    const char *name, *machine, *task, *out, *judge;
    int use_local = 0;
    const char *worker;
    int i;

    if (argc < 6) {
        fprintf(stderr, "usage: oc_job_new_op <name> <machine debil|mac|jb> <task_file> "
                        "<out_file> <judge_command> [input_path ...]\n");
        return 2;
    }
    name = argv[1];
    machine = argv[2];
    task = argv[3];
    out = argv[4];
    judge = argv[5];

    if (strcmp(machine, "debil") == 0)
        worker = DEBIL_WORKER;
    else if (strcmp(machine, "mac") == 0)
        worker = MAC_WORKER;
    else if (strcmp(machine, "jb") == 0)
        worker = JB_WORKER;
    else if (strcmp(machine, "jbk") == 0) {
        worker = JBK_WORKER;
        use_local = 1;   /* kilo models */
    } else if (strcmp(machine, "local") == 0) {
        worker = LOCAL_WORKER;
        use_local = 1;
    } else {
        fprintf(stderr, "oc_job_new_op: unknown machine '%s' (expected debil, mac, jb, jbk or local)\n", machine);
        return 2;
    }
    if (!name_ok(name)) {
        fprintf(stderr, "oc_job_new_op: bad name '%s' (letters, digits, underscore and dash only)\n", name);
        return 2;
    }
    if (path_bad(task) || path_bad(out) || path_bad(judge)) {
        fprintf(stderr, "oc_job_new_op: a path or the judge contains a single quote or '..'\n");
        return 2;
    }
    for (i = 6; i < argc; i++) {
        if (path_bad(argv[i])) {
            fprintf(stderr, "oc_job_new_op: input path '%s' contains a single quote or '..'\n", argv[i]);
            return 2;
        }
    }

    printf("# %s.job.pdl (generated by oc_job_new_op, machine %s): regenerate it, do not hand-edit.\n",
           name, machine);
    printf("JOB | %s | %s | 900 | %s | %s\n", name, use_local ? LOCAL_MODELS : MODELS, task, out);
    for (i = 6; i < argc; i++) printf("INPUT | %s\n", argv[i]);
    printf("JUDGE | %s\n", judge);
    printf("%s\n", worker);
    return 0;
}
