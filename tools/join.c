/* join: puts Loguia's source files together into the one loguia.h that people copy.
 *
 *   cc tools/join.c -o join
 *   ./join              writes loguia.h from src/loguia.h and the files it includes
 *   ./join --check      changes nothing; fails if loguia.h is not what it would write
 *
 * Run it in Loguia's folder. Every line of src/loguia.h is copied, except each
 * #include "part" whose file is in src/: that line becomes a comment naming the file,
 * then the file itself. Other #include lines (<stdio.h>, a macro) stay as they are.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { char *data; size_t len, cap; } buffer;

static void add(buffer *b, const char *s, size_t n) {
    if (b->len + n + 1 > b->cap) {
        b->cap = (b->len + n + 1) * 2;
        b->data = (char *)realloc(b->data, b->cap);
        if (!b->data) { fputs("join: out of memory\n", stderr); exit(1); }
    }
    memcpy(b->data + b->len, s, n);
    b->len += n;
    b->data[b->len] = 0;
}

static char *load(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    char *data;
    long n;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    data = (char *)malloc((size_t)n + 1);
    if (!data || fread(data, 1, (size_t)n, f) != (size_t)n) { fclose(f); free(data); return NULL; }
    fclose(f);
    data[n] = 0;
    if (len) *len = (size_t)n;
    return data;
}

/* copies the file src/<name> into out, its own parts joined in too (depth: against loops) */
static int join(buffer *out, const char *name, int depth) {
    char path[512];
    char *text, *line, *end;
    if (depth > 8) { fprintf(stderr, "join: parts include each other: %s\n", name); return 0; }
    snprintf(path, sizeof path, "src/%s", name);
    text = load(path, NULL);
    if (!text) { fprintf(stderr, "join: cannot read %s (run join in Loguia's folder)\n", path); return 0; }
    for (line = text; *line; line = end) {
        const char *p = line;
        end = strchr(line, '\n');
        end = end ? end + 1 : line + strlen(line);
        if (strncmp(p, "#include \"", 10) == 0) {
            const char *q = strchr(p + 10, '"');
            char part[256], partpath[512];
            FILE *f;
            if (q && q < end && (size_t)(q - (p + 10)) < sizeof part) {
                memcpy(part, p + 10, (size_t)(q - (p + 10)));
                part[q - (p + 10)] = 0;
                snprintf(partpath, sizeof partpath, "src/%s", part);
                if ((f = fopen(partpath, "rb")) != NULL) {
                    char mark[300];
                    fclose(f);
                    snprintf(mark, sizeof mark, "/* -------- src/%s */\n", part);
                    add(out, mark, strlen(mark));
                    if (!join(out, part, depth + 1)) { free(text); return 0; }
                    continue;
                }
            }
        }
        add(out, line, (size_t)(end - line));
    }
    free(text);
    return 1;
}

int main(int argc, char **argv) {
    buffer out = {0, 0, 0};
    const int check = argc > 1 && strcmp(argv[1], "--check") == 0;
    size_t old_len = 0;
    char *old;
    FILE *f;
    if (argc > 1 && !check) { fputs("usage: join [--check]\n", stderr); return 2; }
    if (!join(&out, "loguia.h", 0)) return 1;
    old = load("loguia.h", &old_len);
    if (old && old_len == out.len && memcmp(old, out.data, out.len) == 0) {
        puts("loguia.h is up to date");
        return 0;
    }
    if (check) { puts("loguia.h is out of date: run ./join"); return 1; }
    f = fopen("loguia.h", "wb");
    if (!f || fwrite(out.data, 1, out.len, f) != out.len || fclose(f) != 0) { fputs("join: cannot write loguia.h\n", stderr); return 1; }
    printf("wrote loguia.h, %lu bytes\n", (unsigned long)out.len);
    return 0;
}
