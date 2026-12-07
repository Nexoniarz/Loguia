#include <poll.h>
#include <time.h>

static void lg__w_keep(const char *text, size_t n) {
    char *copy = (char *)LOGUIA_MALLOC(n + 1);
    if (!copy) return;                  /* keep what was there */
    memcpy(copy, text, n);
    copy[n] = 0;
    LOGUIA_FREE(lg__w.clip);            /* after the copy: text may be the old clip itself */
    lg__w.clip = copy;
}
