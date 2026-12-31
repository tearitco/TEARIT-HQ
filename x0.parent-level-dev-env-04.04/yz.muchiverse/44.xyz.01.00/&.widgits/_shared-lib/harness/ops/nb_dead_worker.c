/* nb_dead_worker: a browser worker that dies as soon as it is given work (stands in for a crash). It reads the first byte of the first command and exits. */
#include <unistd.h>
int main(void) { char c; (void)!read(0, &c, 1); return 1; }
