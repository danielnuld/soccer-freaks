/* visibility.c: what is on the screen, to send nothing else. */
#include "internal.h"

enum { WIDTH = 640, HEIGHT = 448 };

int box_visibility(const float lo[3], const float hi[3], int halvings)
{
    float x, y, x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    int in_front = 0;
    for (int k = 0; k < 8; k++) {
        Vec3 corner = {k & 1 ? hi[0] : lo[0], k & 2 ? hi[1] : lo[1], k & 4 ? hi[2] : lo[2]};
        if (!fk_project(corner, &x, &y)) continue;
        in_front++;
        x0 = minf(x, x0);
        x1 = maxf(x, x1);
        y0 = minf(y, y0);
        y1 = maxf(y, y1);
    }
    if (in_front == 0) return OUTSIDE;
    if (in_front == 8) {
        if (x0 > 0 && x1 < WIDTH && y0 > 0 && y1 < HEIGHT) return INSIDE;
        return x1 > 0 && x0 < WIDTH && y1 > 0 && y0 < HEIGHT ? PARTLY_INSIDE : OUTSIDE;
    }
    if (!halvings) return PARTLY_INSIDE;
    int longest = 0;
    for (int k = 1; k < 3; k++)
        if (hi[k] - lo[k] > hi[longest] - lo[longest]) longest = k;
    float middle_lo[3] = {lo[0], lo[1], lo[2]}, middle_hi[3] = {hi[0], hi[1], hi[2]};
    middle_lo[longest] = middle_hi[longest] = (lo[longest] + hi[longest]) * .5f;
    return box_visibility(lo, middle_hi, halvings - 1) || box_visibility(middle_lo, hi, halvings - 1);
}

int is_near_screen(Vec3 p, float margin, float *x, float *y)
{
    if (!fk_project(p, x, y)) return 0;
    return *x >= -margin && *x <= WIDTH + margin && *y >= -margin && *y <= HEIGHT + margin;
}

Projected project(float x, float y, float z)
{
    Projected p = {0};
    p.in_front  = fk_project(vec3(x, y, z), &p.x, &p.y);
    return p;
}

int is_segment_outside(Projected a, Projected b, float margin_x, float margin_y)
{
    if (!a.in_front && !b.in_front) return 1;
    if (!a.in_front || !b.in_front) return 0;
    return (a.x < -margin_x && b.x < -margin_x) || (a.x > WIDTH + margin_x && b.x > WIDTH + margin_x) ||
           (a.y < -margin_y && b.y < -margin_y) || (a.y > HEIGHT + margin_y && b.y > HEIGHT + margin_y);
}
