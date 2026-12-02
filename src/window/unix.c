#include <poll.h>
#include <time.h>

static void lg__w_keep(const char *text, size_t n) {
    LOGUIA_FREE(lg__w.clip);
    lg__w.clip = (char *)LOGUIA_MALLOC(n + 1);
    memcpy(lg__w.clip, text, n);
    lg__w.clip[n] = 0;
}
