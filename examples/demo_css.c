/* A window made from demo.ui and styled by demo.css. Both are read again while it runs,
 * so edit them and save. Run it in this folder, or give the folder:
 *
 *   cc demo_css.c -o demo_css -lX11 && ./demo_css
 */
#define LOGUIA_IMPLEMENTATION
#define LOGUIA_WINDOW
#include "../loguia.h"
#include <stdio.h>
#include <string.h>

/* a mistake stays in the file until it is fixed: say it once, not at every look */
static void report(const char *path, int result, const char *error, char *said) {
    if (result < 0 && *error && strcmp(error, said)) { printf("%s: %s\n", path, error); fflush(stdout); strcpy(said, error); }
    else if (result >= 0) *said = 0;
}

int main(int argc, char **argv) {
    const char *folder = argc > 1 ? argv[1] : ".";
    char ui_path[1024], css_path[1024], error[200] = "", ui_said[200] = "", css_said[200] = "";
    lg_retained *ui = 0;
    double checked = -1;

    snprintf(ui_path, sizeof ui_path, "%s/demo.ui", folder);
    snprintf(css_path, sizeof css_path, "%s/demo.css", folder);
    if (!lg_window_open("Loguia .ui + .css", 480, 370)) return 1;

    while (lg_window_begin_frame()) {
        if (lg_time() - checked > 0.5) {        /* twice a second: have the files changed? */
            checked = lg_time();
            report(ui_path, lg_ui_reload_file(&ui, ui_path, error, sizeof error), error, ui_said);
            if (ui) report(css_path, lg_ui_style_file(ui, css_path, error, sizeof error), error, css_said);
        }
        if (ui) {
            lg_node *save = lg_ui_find(ui, "save"), *status = lg_ui_find(ui, "status");
            lg_retained_draw(ui);
            if (lg_node_events(save) & LG_NODE_ACTIVATED) lg_node_set_label(status, "Saved.");
        } else if (lg_begin("Problem", 20, 20, 420, 120, 0)) {
            lg_text_wrapped(*ui_said ? ui_said : "demo.ui was not found in this folder.");
            lg_end();
        } else lg_end();
        lg_window_end_frame(0x0A0A0EFF);
    }
    lg_retained_destroy(ui);
    lg_window_close();
    return 0;
}
