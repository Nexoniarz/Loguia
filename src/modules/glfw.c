/* ======================================================================================
   LOGUIA_GLFW: input from a GLFW window
   ====================================================================================== */
#ifndef GLFW_VERSION_MAJOR
#include <GLFW/glfw3.h>
#endif

static lg_context *lg__glfw_owner(GLFWwindow *window) {
    lg_context *ctx;
    for (ctx = &lg__default_context; ctx; ctx = ctx->next) if (ctx->glfw_window == window) return ctx;
    return NULL;
}

static void lg__glfw_button(GLFWwindow *w, int button, int action, int mods) {
    lg_context *ctx = lg__glfw_owner(w), *previous;
    (void)mods;
    if (!ctx) return;
    previous = lg_context_set(ctx);
    lg_input_mouse_button(button == GLFW_MOUSE_BUTTON_LEFT ? 0 : button == GLFW_MOUSE_BUTTON_RIGHT ? 1 : 2, action != GLFW_RELEASE);
    lg_context_set(previous);
}
static void lg__glfw_cursor(GLFWwindow *w, double x, double y) {
    lg_context *ctx = lg__glfw_owner(w);
    if (ctx) { ctx->state.mx = (float)x * ctx->glfw_mouse; ctx->state.my = (float)y * ctx->glfw_mouse; }
}
static void lg__glfw_scroll(GLFWwindow *w, double dx, double dy) {
    lg_context *ctx = lg__glfw_owner(w);
    (void)dx;
    if (ctx) ctx->state.wheel += (float)dy;
}
static void lg__glfw_char(GLFWwindow *w, unsigned int cp) {
    lg_context *ctx = lg__glfw_owner(w), *previous;
    if (!ctx) return;
    previous = lg_context_set(ctx);
    lg_input_char(cp);
    lg_context_set(previous);
}
static void lg__glfw_key(GLFWwindow *w, int key, int scancode, int action, int mods) {
    lg_context *ctx = lg__glfw_owner(w), *previous;
    int k = LG_KEY_NONE;
    (void)scancode; (void)mods;
    if (!ctx) return;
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
    previous = lg_context_set(ctx);
    lg_input_key(k, action != GLFW_RELEASE);
    lg_context_set(previous);
}
static const char *lg__glfw_get_clip(void *user) { return glfwGetClipboardString((GLFWwindow *)user); }
static void lg__glfw_set_clip(void *user, const char *text) { glfwSetClipboardString((GLFWwindow *)user, text); }

LGDEF void lg_glfw_init(struct GLFWwindow *window) {
    lg_context *old;
    if (!window) {
        lg__current->glfw_window = NULL;
        lg_set_clipboard(NULL, NULL, NULL);
        return;
    }
    old = lg__glfw_owner(window);
    if (old && old != lg__current) {
        old->glfw_window = NULL;
        if (old->state.clip_get == lg__glfw_get_clip && old->state.clip_user == window) {
            old->state.clip_get = NULL;
            old->state.clip_set = NULL;
            old->state.clip_user = NULL;
        }
    }
    lg__current->glfw_window = window;
    lg__current->glfw_time = glfwGetTime();
    lg__current->glfw_mouse = 1;
    glfwSetMouseButtonCallback(window, lg__glfw_button);
    glfwSetCursorPosCallback(window, lg__glfw_cursor);
    glfwSetScrollCallback(window, lg__glfw_scroll);
    glfwSetCharCallback(window, lg__glfw_char);
    glfwSetKeyCallback(window, lg__glfw_key);
    lg_set_clipboard(lg__glfw_get_clip, lg__glfw_set_clip, window);
}
LGDEF void lg_glfw_begin_frame(void) {
    GLFWwindow *window = lg__current->glfw_window;
    int w, h, fw, fh;
    float scale = 1, scale_y = 1;
    double now = glfwGetTime();
    if (!window) return;
    glfwGetWindowSize(window, &w, &h);
    glfwGetFramebufferSize(window, &fw, &fh);
    /* The interface is measured in units that the screen's scale turns into pixels. Some systems
       (Wayland, macOS) already count the window and the mouse in such units, others (X11, Windows)
       count in pixels: dividing the pixel size by the scale gives the same result on all of them. */
#if GLFW_VERSION_MAJOR > 3 || (GLFW_VERSION_MAJOR == 3 && GLFW_VERSION_MINOR >= 3)
    glfwGetWindowContentScale(window, &scale, &scale_y);
#else
    if (w > 0) scale = (float)fw / (float)w;
#endif
    (void)scale_y;
    if (scale <= 0) scale = 1;
    lg__current->glfw_mouse = w > 0 ? (float)fw / (float)w / scale : 1;
    lg_set_pixel_scale(scale);
    lg_begin_frame((float)fw / scale, (float)fh / scale, (float)(now - lg__current->glfw_time));
    lg__current->glfw_time = now;
}
