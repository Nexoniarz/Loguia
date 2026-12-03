/* Clip rectangles are in UI units. All three native GPU APIs use a top-left scissor. */
static int lg__gpu_clip(const lg_cmd *cmd, int width, int height, int rect[4]) {
    float sx = (float)width / lg__c.w, sy = (float)height / lg__c.h;
    if (!(cmd->clip_w > 0) || !(cmd->clip_h > 0) || cmd->clip_x != cmd->clip_x || cmd->clip_y != cmd->clip_y) return 0;
    rect[0] = (int)lg__clamp(cmd->clip_x * sx, 0, (float)width);
    rect[1] = (int)lg__clamp(cmd->clip_y * sy, 0, (float)height);
    rect[2] = (int)lg__clamp((cmd->clip_x + cmd->clip_w) * sx + 0.999f, (float)rect[0], (float)width);
    rect[3] = (int)lg__clamp((cmd->clip_y + cmd->clip_h) * sy + 0.999f, (float)rect[1], (float)height);
    return rect[0] < rect[2] && rect[1] < rect[3];
}
