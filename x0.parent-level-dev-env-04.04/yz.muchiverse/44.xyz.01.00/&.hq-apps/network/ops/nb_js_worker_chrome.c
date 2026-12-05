/* nb_js_worker_chrome.c - C/+x launcher for the real-browser (Chromium/puppeteer)
 * NB worker. Speaks the same framed NB protocol on stdin/stdout; the Node script
 * drives headless Chrome. Used for CF/engine A/B against nb_js_worker.+x (QuickJS).
 *
 * DEPENDENCY: requires Node + Puppeteer + Chromium. This is NOT the default NB
 * worker; default is QuickJS nb_js_worker.+x. Select via NB_JS_WORKER or
 * NB_BROWSER_WORKER_AUTO=1 + NB_BROWSER_WORKER_DOMAINS.
 *
 * Script resolution: NB_CHROME_WORKER_SCRIPT env, else NB_V8_WORKER_SCRIPT env, else
 * <dirname(argv[0])>/nb_js_worker_chrome.mjs, else
 * <dirname(argv[0])>/../nb_js_worker_chrome.mjs.
 */
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int file_ok(const char *p){ return p && p[0] && access(p, R_OK)==0; }

int main(int argc, char **argv){
  (void)argc;
  const char *script = getenv("NB_CHROME_WORKER_SCRIPT");
  if (!file_ok(script)) script = getenv("NB_V8_WORKER_SCRIPT");
  char cand1[PATH_MAX]; cand1[0]=0;
  char cand2[PATH_MAX]; cand2[0]=0;
  if ((!script || !script[0]) && argv && argv[0]){
    char self[PATH_MAX]; self[0]=0;
    ssize_t n = readlink("/proc/self/exe", self, sizeof(self)-1);
    if (n < 0) { strncpy(self, argv[0], sizeof(self)-1); self[sizeof(self)-1]=0; n=(ssize_t)strlen(self); }
    else self[n]=0;
    char *sl = strrchr(self, '/');
    if (sl){
      *sl = 0;
      snprintf(cand1, sizeof(cand1), "%s/nb_js_worker_chrome.mjs", self);
      snprintf(cand2, sizeof(cand2), "%s/../nb_js_worker_chrome.mjs", self);
      *sl = '/';
    }
  }
  if (!file_ok(script)) script = file_ok(cand1) ? cand1 : (file_ok(cand2) ? cand2 : script);
  if (!file_ok(script)){
    fprintf(stderr, "nb_js_worker_chrome: no script (set NB_CHROME_WORKER_SCRIPT)\n");
    return 2;
  }
  const char *node = getenv("NB_CHROME_NODE");
  if (!node || !node[0]) node = getenv("NB_V8_NODE");
  if (!node || !node[0]) node = "node";
  char *const nargv[] = {(char*)node, (char*)script, NULL};
  execvp(node, nargv);
  fprintf(stderr, "nb_js_worker_chrome: exec node failed: %s\n", strerror(errno));
  return 127;
}
