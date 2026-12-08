/* LOGUIA_FILES without a screen: listing, new names, copying, moving to the trash and pinning,
   all inside a folder it makes in the current one.
       cc -std=c99 files_test.c -o files_test && ./files_test            (Windows: cl files_test.c) */
#define LOGUIA_IMPLEMENTATION
#define LOGUIA_FILES
#include "../loguia.h"

static int failed;
#define CHECK(x) do { if (!(x)) { printf("failed at line %d: %s\n", __LINE__, #x); failed = 1; } } while (0)

static void write_file(const char *path, const char *text) {
    FILE *f = fopen(path, "wb");
    if (f) { fputs(text, f); fclose(f); }
}

int main(void) {
    char root[LG__FS_PATH] = "lg_files_test", a[LG__FS_PATH], b[LG__FS_PATH], c[LG__FS_PATH];
    lg_files *f;
    lg__fs_list *l;
    int i;
#ifdef _WIN32
    _putenv_s("USERPROFILE", "lg_files_test");
#else
    setenv("HOME", "lg_files_test", 1);
    setenv("XDG_DATA_HOME", "lg_files_test/data", 1);
#endif
    CHECK(lg__fs_mkdir(root));
    lg__fs_join(a, root, "box");
    CHECK(lg__fs_mkdir(a));
    lg__fs_join(b, a, "file10.txt"); write_file(b, "ten");
    lg__fs_join(b, a, "file9.txt"); write_file(b, "nine");

    lg_init();
    f = lg_files_open(a, LG_FILES_MULTIPLE);
    CHECK(f != 0);
    l = lg__fs_get(f, f->dir);
    CHECK(l->n == 2 && !strcmp(l->e[0].name, "file9.txt"));     /* 9 before 10 */
    for (i = 0; i < 3; i++) {
        lg_begin_frame(1000, 700, 0.016f);
        lg_begin("test", 0, 0, 1000, 700, 0);
        CHECK(lg_files_show(f, 960, 620) == 0);
        lg_end();
        lg_end_frame();
        lg__fs_pick(f, "file9.txt", 0);
    }

    /* copy and paste beside the original: it gets a new name */
    lg__fs_hold(f, 0);
    lg__fs_paste(f);
    for (i = 0; i < 100 && (f->jobs || f->in); i++) lg__fs_work(f);
    lg__fs_join(c, a, "file9 (2).txt");
    CHECK(lg__fs_exists(c));

    /* a rename never goes over something */
    lg__fs_join(b, a, "file10.txt");
    CHECK(!lg__fs_move(c, b));

    /* dragging into a folder moves; onto the same name it does not */
    lg__fs_join(b, a, "inner");
    CHECK(lg__fs_mkdir(b));
    lg__fs_join(b, a, "file10.txt");
    {
        char inner[LG__FS_PATH], moved[LG__FS_PATH];
        lg__fs_join(inner, a, "inner");
        lg__fs_move_into(f, b, inner);
        lg__fs_join(moved, inner, "file10.txt");
        CHECK(lg__fs_exists(moved) && !lg__fs_exists(b));
        write_file(b, "another");
        lg__fs_move_into(f, b, inner);
        CHECK(lg__fs_exists(b));
        lg__fs_move_into(f, inner, inner);
        CHECK(lg__fs_exists(inner));
    }

    lg__fs_pin(f, a, 1);
    CHECK(lg__fs_pinned(f, a));
    lg__fs_pin(f, a, 0);
    CHECK(!lg__fs_pinned(f, a));

#ifndef _WIN32
    lg__fs_trash(f, c);
    CHECK(!lg__fs_exists(c));
#ifndef __APPLE__
    CHECK(lg__fs_exists("lg_files_test/data/Trash/files/file9 (2).txt"));
    CHECK(lg__fs_exists("lg_files_test/data/Trash/info/file9 (2).txt.trashinfo"));
#endif
#endif
    lg_files_close(f);
    printf(failed ? "files: FAILED\n" : "files: all checks passed\n");
    return failed;
}
