/* ======================================================================================
   LOGUIA_GLFW: input from a GLFW window
   ====================================================================================== */
#ifndef GLFW_VERSION_MAJOR
#include <GLFW/glfw3.h>
#endif

static GLFWwindow *lg__glfw_win;
static double lg__glfw_time;
static float lg__glfw_mouse = 1;        /* GLFW's mouse coordinates to interface units */

static void lg__glfw_button(GLFWwindow *w, int button, int action, int mods) {
    (void)w; (void)mods;
    lg_input_mouse_button(button == GLFW_MOUSE_BUTTON_LEFT ? 0 : button == GLFW_MOUSE_BUTTON_RIGHT ? 1 : 2, action != GLFW_RELEASE);
}
static void lg__glfw_cursor(GLFWwindow *w, double x, double y) { (void)w; lg_input_mouse_pos((float)x * lg__glfw_mouse, (float)y * lg__glfw_mouse); }
static void lg__glfw_scroll(GLFWwindow *w, double dx, double dy) { (void)w; lg_input_scroll((float)dx, (float)dy); }
static void lg__glfw_char(GLFWwindow *w, unsigned int cp) { (void)w; lg_input_char(cp); }
static void lg__glfw_key(GLFWwindow *w, int key, int scancode, int action, int mods) {
    int k = LG_KEY_NONE;
    (void)w; (void)scancode; (void)mods;
    switch (key) {
    case GLFW_KEY_LEFT: k = LG_KEY_LEFT; break;         case GLFW_KEY_RIGHT: k = LG_KEY_RIGHT; break;
    case GLFW_KEY_UP: k = LG_KEY_UP; break;             case GLFW_KEY_DOWN: k = LG_KEY_DOWN; break;
    case GLFW_KEY_HOME: k = LG_KEY_HOME; break;         case GLFW_KEY_END: k = LG_KEY_END; break;
    case GLFW_KEY_BACKSPACE: k = LG_KEY_BACKSPACE; break; case GLFW_KEY_DELETE: k = LG_KEY_DELETE; break;
    case GLFW_KEY_ENTER: case GLFW_KEY_KP_ENTER: k = LG_KEY_ENTER; break;
    case GLFW_KEY_TAB: k = LG_KEY_TAB; break;           case GLFW_KEY_ESCAPE: k = LG_KEY_ESCAPE; break;
    case GLFW_KEY_LEFT_SHIFT: case GLFW_KEY_RIGHT_SHIFT: k = LG_KEY_SHIFT; break;
    /* on macOS the Command key does what Ctrl does elsewhere */
    case GLFW_KEY_LEFT_CONTROL: case GLFW_KEY_RIGHT_CONTROL: case GLFW_KEY_LEFT_SUPER: case GLFW_KEY_RIGHT_SUPER: k = LG_KEY_CTRL; break;
    case GLFW_KEY_A: k = LG_KEY_A; break;               case GLFW_KEY_C: k = LG_KEY_C; break;
    case GLFW_KEY_V: k = LG_KEY_V; break;               case GLFW_KEY_X: k = LG_KEY_X; break;
    case GLFW_KEY_Z: k = LG_KEY_Z; break;               case GLFW_KEY_Y: k = LG_KEY_Y; break;
    case GLFW_KEY_SPACE: k = LG_KEY_SPACE; break;
    case GLFW_KEY_PAGE_UP: k = LG_KEY_PAGE_UP; break;   case GLFW_KEY_PAGE_DOWN: k = LG_KEY_PAGE_DOWN; break;
    }
    lg_input_key(k, action != GLFW_RELEASE);
}
static const char *lg__glfw_get_clip(void *user) { return glfwGetClipboardString((GLFWwindow *)user); }
static void lg__glfw_set_clip(void *user, const char *text) { glfwSetClipboardString((GLFWwindow *)user, text); }

LGDEF void lg_glfw_init(struct GLFWwindow *window) {
    lg__glfw_win = window;
    lg__glfw_time = glfwGetTime();
    glfwSetMouseButtonCallback(window, lg__glfw_button);
    glfwSetCursorPosCallback(window, lg__glfw_cursor);
    glfwSetScrollCallback(window, lg__glfw_scroll);
    glfwSetCharCallback(window, lg__glfw_char);
    glfwSetKeyCallback(window, lg__glfw_key);
    lg_set_clipboard(lg__glfw_get_clip, lg__glfw_set_clip, window);
}
LGDEF void lg_glfw_begin_frame(void) {
    int w, h, fw, fh;
    float scale = 1, scale_y = 1;
    double now = glfwGetTime();
    glfwGetWindowSize(lg__glfw_win, &w, &h);
    glfwGetFramebufferSize(lg__glfw_win, &fw, &fh);
    /* The interface is measured in units that the screen's scale turns into pixels. Some systems
       (Wayland, macOS) already count the window and the mouse in such units, others (X11, Windows)
       count in pixels: dividing the pixel size by the scale gives the same result on all of them. */
#if GLFW_VERSION_MAJOR > 3 || (GLFW_VERSION_MAJOR == 3 && GLFW_VERSION_MINOR >= 3)
    glfwGetWindowContentScale(lg__glfw_win, &scale, &scale_y);
#else
    if (w > 0) scale = (float)fw / (float)w;
#endif
    (void)scale_y;
    if (scale <= 0) scale = 1;
    lg__glfw_mouse = w > 0 ? (float)fw / (float)w / scale : 1;
    lg_set_pixel_scale(scale);
    lg_begin_frame((float)fw / scale, (float)fh / scale, (float)(now - lg__glfw_time));
    lg__glfw_time = now;
}
