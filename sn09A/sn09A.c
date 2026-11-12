#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <windows.h>
#include "resource.h"
#include <math.h>
#define max(a,b) (((a) > (b)) ? (a) : (b))
#define SCORE 15

#define count 23456
#define orange (struct color){255,177,0,255}
#define cyan (struct color){0,255,255,255}
#define yellow (struct color){255,255,0,255}
#define white (struct color){255,255,255,255}
#define red (struct color){255,0,0,255,0 ,0}
#define black (struct color){0,0,0,255,255,255}
#define green (struct color){0,255,0,0, 255, 0}
#define blue (struct color){0,0,255,0, 0, 255}
#define magenta (struct color){255,0,255,0, 0, 255}

struct item { int id, c; };
struct set { struct item d[count]; int len; };
struct v2 { double x, y; };
struct v3 { double x, y, z; };
struct v4 { float x, y, z, w; };
struct m3 { double a[3][3]; };
struct m4 { float m[4][4]; };
struct tf { struct v3 p, s, r; };
struct ray { struct v3 a, d; };
struct color { char r, g, b, ar, ag, ab; };
struct pixel { char r, g, b, a; };
struct color pal[8];

enum type { 
 node, tpoint, tline, ttri, ring, leaf, edge, tpoly, mesh, instance, cam, TA,
 sphere, box, button, ray
};
enum channel { main, ch2, noise, ifc=100, ifc2 };
struct frame { int width; int height; unsigned char* pixels; } frame;
struct node {
    char name[8], type, is_spawned, is_attached, channel, depth, ba, bb, group;
    int ia, ib, ic, at;
    double x, y, z, sx, sy, sz, rx, ry, rz; struct color c;
};

struct action { char a, a1, a2, a3;  };
struct card { struct action log[1234]; };
struct state {
    struct node scene[count];
    int child[count];
    int nodes, frames, spawned, cx, cy, mx, my;
    char quit, log, channel, score, round, is_mouse, is_ui;
    int gems, select, mesh1, cam1, fov, speed;
    double time, frame;
    struct frame a;
    struct pixel atlas[256 * 256];
    struct card mc[16];
};
struct state s, def;
#define nd s.scene[i]
#define lp for (int i = 0; i < count; i++) {

float lerp(double a, double b, double f) {
    float r = a * (1.0 - f) + (b * f);
    return r;
}
float len(struct v2 v) { return sqrt(v.x * v.x + v.y * v.y); };
float dist(struct v2 a, struct v2 b) { return len((struct v2) { a.x - b.x, a.y - b.y }); };
int v2_box(double x, double y, double cx, double cy, double w, double h) {
    if ((x > cx && x < cx + w) && (y > cy && y < cy + h)) return 1;
    else   return 0;
}
int v2_circle(struct v2 v, struct v2 c, float r) {
    if (dist(v, c) < r) return 1;
    return 0;
}
struct v2 rot(struct v2 a, float r) {
    return (struct v2) {
        a.x* cos(r) - a.y * sin(r),
            a.x* sin(r) + a.y * cos(r)
    };
}
struct v2 rot_or(struct v2 a, struct v2 o, float r) {
    a = rot((struct v2) { a.x - o.x, a.y - o.y }, r);
    return   (struct v2) { a.x + o.x, a.y + o.y };
}

double length(struct v3 v) { return sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }
struct v3 sub_v3(struct v3 A, struct v3 B) {
    return (struct v3) { A.x-B.x, A.y-B.y, A.z-B.z };
}
struct v3 normalize(struct v3 v) {
    float len = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
    return (struct v3) { v.x / len, v.y / len, v.z / len };
}
double dot(struct v3 a, struct v3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
struct v3 cross(struct v3 a, struct v3 b) {
    return (struct v3) {
        a.y* b.z - a.z * b.y,
            a.z* b.x - a.x * b.z,
            a.x* b.y - a.y * b.x
    };
}

struct ray path(
    struct v3 eye, struct v3 u, struct v3 v, struct v3 w,
    float fov, float aspect, int x, int y, int W, int H) {
    float half_fov = tanf((fov * 3.14159265f) / 360.0f);

    float px = ((2.0f * ((float)x + 0.5f)) / (float)W - 1.0f) * aspect * half_fov;
    float py = (1.0f - (2.0f * ((float)y + 0.5f)) / (float)H) * half_fov;

    struct ray ray;
    ray.a = eye;
    ray.d.x = px * u.x + py * v.x - w.x;
    ray.d.y = px * u.y + py * v.y - w.y;
    ray.d.z = px * u.z + py * v.z - w.z;
    ray.d = normalize(ray.d);

    return ray;
}

struct m4 identity4() {
    struct m4 out = { 0 };
    out.m[0][0] = out.m[1][1] = out.m[2][2] = out.m[3][3] = 1.0f;
    return out;
}

struct v4 m4_mul_v4(struct m4 M, struct v4 v) {
    struct v4 out;
    out.x = M.m[0][0] * v.x + M.m[0][1] * v.y + M.m[0][2] * v.z + M.m[0][3] * v.w;
    out.y = M.m[1][0] * v.x + M.m[1][1] * v.y + M.m[1][2] * v.z + M.m[1][3] * v.w;
    out.z = M.m[2][0] * v.x + M.m[2][1] * v.y + M.m[2][2] * v.z + M.m[2][3] * v.w;
    out.w = M.m[3][0] * v.x + M.m[3][1] * v.y + M.m[3][2] * v.z + M.m[3][3] * v.w;
    return out;
}
struct m4 m4_mul(struct m4 A, struct m4 B) {
    struct m4 C = { 0 };
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            C.m[i][j] = A.m[i][0] * B.m[0][j] + A.m[i][1] * B.m[1][j]
            + A.m[i][2] * B.m[2][j] + A.m[i][3] * B.m[3][j];
    return C;
}

struct m4 view(struct v3 eye, struct v3 u, struct v3 v, struct v3 w) {
    struct m4 view = identity4();
    view.m[0][0] = u.x;  view.m[0][1] = u.y;  view.m[0][2] = u.z;
    view.m[1][0] = v.x;  view.m[1][1] = v.y;  view.m[1][2] = v.z;
    view.m[2][0] = w.x;  view.m[2][1] = w.y;  view.m[2][2] = w.z;

    view.m[0][3] = -(eye.x * u.x + eye.y * u.y + eye.z * u.z);
    view.m[1][3] = -(eye.x * v.x + eye.y * v.y + eye.z * v.z);
    view.m[2][3] = -(eye.x * w.x + eye.y * w.y + eye.z * w.z);
    return view;
}
struct m4 proj(float fov, float aspect, float near_plane, float far_plane) {
    struct m4 proj = { 0 };
    float scale = 1.0f / tanf((fov * 3.14159265f) / 360.0f);
    proj.m[0][0] = scale / aspect;
    proj.m[1][1] = scale;
    proj.m[2][2] = -(far_plane + near_plane) / (far_plane - near_plane);
    proj.m[2][3] = -(2.0f * far_plane * near_plane) / (far_plane - near_plane);
    proj.m[3][2] = -1.0f;
    return proj;
}
int trans_cam(
    struct v3 world_pos, struct m4 view_proj, int screen_width,
    int screen_height, struct v3* out_screen)
{
    struct v4 vertex = { world_pos.x, world_pos.y, world_pos.z, 1.0f };
    struct v4 clip_space = m4_mul_v4(view_proj, vertex);

    if (clip_space.w <= 0.0f) return 0;

    float ndc_x = clip_space.x / clip_space.w;
    float ndc_y = clip_space.y / clip_space.w;
    float ndc_z = clip_space.z / clip_space.w;

    out_screen->x = ((ndc_x + 1.0f) * 0.5f) * (float)screen_width;
    out_screen->y = ((1.0f - ndc_y) * 0.5f) * (float)screen_height;
    out_screen->z = ndc_z;
    return 1;
}

struct m3 identity3() {
    return (struct m3) { .a = { {1,0,0},{0,1,0},{0,0,1} } };
}
struct m3 m3_mul(struct m3 A, struct m3 B) {
    struct m3 C;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            C.a[i][j] = A.a[i][0] * B.a[0][j]
            + A.a[i][1] * B.a[1][j]
            + A.a[i][2] * B.a[2][j];
    return C;
}
struct v3 m3_mul_v3(struct m3 M, struct v3 v) {
    return (struct v3) {
        M.a[0][0] * v.x + M.a[0][1] * v.y + M.a[0][2] * v.z,
            M.a[1][0] * v.x + M.a[1][1] * v.y + M.a[1][2] * v.z,
            M.a[2][0] * v.x + M.a[2][1] * v.y + M.a[2][2] * v.z
    };
}
struct m3 m3_rot_x(double r) {
    double c = cos(r), s = sin(r);
    return (struct m3) { .a = { {1, 0, 0},{0, c,-s},{0, s, c} } };
}
struct m3 m3_rot_y(double r) {
    double c = cos(r), s = sin(r);
    return (struct m3) { .a = { { c, 0, s},{ 0, 1, 0},{-s, 0, c} } };
}
struct m3 m3_rot_z(double r) {
    double c = cos(r), s = sin(r);
    return (struct m3) { .a = { { c,-s, 0},{ s, c, 0},{ 0, 0, 1} } };
}
struct m3 angle_rot(struct v3 r) {
    return m3_mul(m3_rot_z(r.z),
        m3_mul(m3_rot_y(r.y), m3_rot_x(r.x)));
}
struct v3 tf_apply(struct tf T, struct v3 v) {
    struct v3 p = { v.x * T.s.x, v.y * T.s.y, v.z * T.s.z };
    p = m3_mul_v3(angle_rot(T.r), p);
    return (struct v3) { p.x + T.p.x, p.y + T.p.y, p.z + T.p.z };
}
struct xform { struct m3 R; struct v3 s, p; };

struct xform xform_build(struct tf T) {
    return (struct xform) { .R = angle_rot(T.r), .s = T.s, .p = T.p };
}
struct v3 xform_apply(struct xform X, struct v3 v) {
    v.x *= X.s.x;  v.y *= X.s.y;  v.z *= X.s.z;
    v = m3_mul_v3(X.R, v);
    return (struct v3) { v.x + X.p.x, v.y + X.p.y, v.z + X.p.z };
}

struct v3 m3_right(struct m3 R) { return (struct v3) { R.a[0][0], R.a[1][0], R.a[2][0] }; }
struct v3 m3_up(struct m3 R) { return (struct v3) { R.a[0][1], R.a[1][1], R.a[2][1] }; }
struct v3 m3_forward(struct m3 R) { return (struct v3) { R.a[0][2], R.a[1][2], R.a[2][2] }; }

void delete(int id) {
    s.scene[id].is_spawned = 0; s.spawned--;
}
int slot() {
    if (!s.scene[s.nodes % count].is_spawned) return s.nodes % count;
    for (int i = 0; i < count; i++) {
        if (!s.scene[i].is_spawned) return i;
    }
    return -1;
}
int spawn(struct node n) {
    int sl = slot();
    if (sl == -1) return sl;
    n.is_spawned = 1;
    if (n.sx == 0) {
        n.sx = 1.; n.sy = 1.; n.sz = 1.;
    }
    s.scene[sl] = n;
    s.spawned++;
    s.nodes++;
    return sl;
}
void point(struct frame f, int x, int y, struct color c) {
    if (x >= 0 && x < f.width && y >= 0 && y < f.height) {
        f.pixels[0 + (int)(x + y * f.width) * 4] = c.b;
        f.pixels[1 + (int)(x + y * f.width) * 4] = c.g;
        f.pixels[2 + (int)(x + y * f.width) * 4] = c.r;
    }
}

void ring2(struct frame f, struct v2 o, struct color c, float radius) {
    for (int i = 0; i < 133; i++) {
        int x = o.x + (int)(radius * cos(i));
        int y = o.y + (int)(radius * sin(i));
        point(f, x, y, c);
    }
}
void circle(struct frame f, struct v2 o, struct color c, float radius) {
    for (int i = 1; i < 4; i++) {
        ring2(f, o, c, radius / i);
    }
}
void line(struct frame f, struct v2 a, struct v2 b, struct v2 o,
    struct color c, float an) {
    a = rot_or(a, o, an);
    b = rot_or(b, o, an);
    int d = dist(a, b);
    if (d > 333) d = 333;
    for (int i = 0; i <= d; i++) {
        point(f,
            lerp(a.x, b.x, i / (float)d),
            lerp(a.y, b.y, i / (float)d), c);
    }
}
void tri(struct frame f, struct v2 a, struct v2 b, struct v2 c,
    struct v2 o, struct color cl, float r) {
    a = rot_or(a, o, r);
    b = rot_or(b, o, r);
    c = rot_or(c, o, r);
    line(f, b, c, o, cl, 0);
    int d = dist(b, c);
    if (d > 33) d = 33;
    for (int i = 0; i <= d; i++) {
        line(f,
            a,
            (struct v2) {
            lerp(b.x, c.x, i / (float)d),
                lerp(b.y, c.y, i / (float)d)
        },
            o, cl, 0
        );
    };
}

struct v3 ray_at(struct ray r, double t) {
    return (struct v3) {
        r.a.x + t * r.d.x,
            r.a.y + t * r.d.y,
            r.a.z + t * r.d.z
    };
}

double ray_sphere(struct ray r, struct v3 center, double radius) {
    struct v3 v = sub_v3(center, r.a);
    double t_projection = dot(v, r.d);

    double d2 = dot(v, v) - (t_projection * t_projection);
    double r2 = radius * radius;

    if (d2 > r2) return -1.0;
    double t_chord = sqrt(r2 - d2);

    double t0 = t_projection - t_chord;
    double t1 = t_projection + t_chord;

    if (t0 >= 0.0) return t0;
    if (t1 >= 0.0) return t1;

    return -1.0;
}

double ray_plane(struct ray r, struct v3 plane_point, struct v3 plane_normal) {
    double denominator = dot(r.d, plane_normal);
    if (fabs(denominator) < 1e-6) {
        return -1.0;
    }
    struct v3 origin_to_plane = sub_v3(plane_point, r.a);
    double t = dot(origin_to_plane, plane_normal) / denominator;
    return (t >= 0.0) ? t : -1.0;
}

char query(struct ray r) {
    return !(rand() % 15);
}

void load() {
    FILE* fptr = fopen("save_nr", "rb");
    fread(&s, sizeof(s), 1, fptr);
    fclose(fptr);
}
void init(int q, int w) {

    s.fov = 60.;
    s.a.height = 64;
    s.a.width = 64;
    s.a.pixels = &s.atlas;
    srand(1);

    printf("~  ");

    s.cam1 = spawn((struct node) {
        .type = cam, "cam",
            .x = frame.width * 0.5,
            .y = frame.height * 0.5,
            .z = -300.0,
            .rx = 0, .ry = 0, .rz = 0
    });

    for (int i = 0; i < 33; i++) {
        ring2(s.a, (struct v2) {i, i }, cyan, i%17);
        ring2(s.a, (struct v2) { rand() % 64, rand() % 64 }, green, i % 3);
    }
    spawn((struct node) { .type = box, "box" });

    s.mesh1 = spawn((struct node) { .type = mesh, "mesh" });
    for (int i = 0; i < 12; i++) {
        spawn((struct node) {
            .type = tpoint, "point", .is_attached = 1, .channel = -2,
                .x = rand() % 12, .y = rand() % 12, .z = rand() % 12, .c = cyan, .at = s.mesh1
        });
        if (!(rand() % 3)) spawn((struct node) {
            .type = edge, "edge",
                .sx = 23, .at = s.mesh1, .is_attached = 1, .channel = -2,
                .c = cyan, .rx = i, .ia = s.mesh1 + rand() % 12, .ib = s.mesh1 + rand() % 12
        });
        if (!(rand() % 3)) spawn((struct node) {
            .type = ring, "ring",
                .sx = i, .at = s.mesh1, .is_attached = 1, .channel = -2,
                .c = blue, .x = rand() % 12, .y = rand() % 12, .z = rand() % 12
        });
        if (!(rand() % 5))  spawn((struct node) {
            .type = tpoly, "tpoly", .is_attached = 1,
                .sx = 23, .at = s.mesh1, .channel = -2,
                .c = magenta, .rx = i,
                .ia = s.mesh1 + rand() % 12, .ib = s.mesh1 + rand() % 12, .ic = s.mesh1 + rand() % 12
        });
    }
    for (int i = 0; i < q * 3; i++) {
        spawn((struct node) {
            .type = ring, "ring", .x = rand() % 1111, .y = rand() % 222, .z = rand() % 122,
                .sx = 2 + rand() % 16,
                .c = black
        });
    }
    for (int i = 0; i < q * 15; i++) {
        spawn((struct node) {
            .type = tpoint, "point",
                .x = rand() % frame.width, .y = rand() % frame.height, .z = 100 - rand() % 200,
                .sx = 2 + rand() % 16,
                .c = green
        });
    }
    for (int i = 0; i < q*7; i++) {
        spawn((struct node) {
            .type = tpoint, "point",
                .x = rand() % 1111, .y = 278+ rand() % 11, .z = -rand() % 1111,
                .sx = 2 + rand() % 16,
                .c = green
        });
    }
    for (int i = 0; i < 5; i++) {
        spawn((struct node) {
            .type = TA, "TA",
                .x = rand() % 1111, .y = 255 + rand() % 11, .z = -rand() % 1111,
                .sx = 6 + rand() % 3,
                .c = orange
        });
    }

    for (int i = 0; i < q * 2; i++) {
        spawn((struct node) {
            .type = tline, "line", .x = rand() % frame.width, .y = rand() % frame.height,
                .sx = 2 + rand() % 16, .rx = i,
                .c = black
        });
    }
    for (int i = 0; i < w * 1; i++) {
        spawn((struct node) {
            .type = ttri, "tri", .x = rand() % frame.width, .y = rand() % frame.height,
                .sx = 2 + rand() % 111, .rx = i,
                .c = black
        });
    }
    for (int i = 0; i < q * 3; i++) {
        spawn((struct node) {
            .type = ring, "ring", .x = rand() % frame.width, .y = rand() % frame.height,
                .sx = 2 + rand() % 16,
                .c = black, .channel = 1
        });
    }
    for (int i = 0; i < q / 3; i++) {
        spawn((struct node) {
            .type = instance, "instance", .ia = s.mesh1,
                .x = rand() % frame.width, .y = rand() % frame.height, .rz = rand() % 13,
                .sx = 1 + rand() % 3, .sy = 1 + rand() % 3, .sz = 1 + rand() % 3,
                .c = blue
        });
    }
    for (int i = 0; i < 12; i++) {
        spawn((struct node) {
            .type = button, "button",
                .x = 128+i*44, .y = 24, .sx=12,
                .c = magenta, .channel=ifc, .bb=i
        });
    }
    for (int i = 0; i < 5; i++) {
        spawn((struct node) {
            .type = sphere, "sphere",
                .x = rand()%345, .y = 300, .sx = 45, .z = rand() % 345,
                .c = green, .channel = 4
        });
    }
    for (int i = 0; i < 15; i++) {
        spawn((struct node) {
            .type = box, "box",
                .x = 555-rand() % 345, .y = 300, .sx = 14, .z = 333-rand() % 345,
                .c = red, .rx = rand() % 345
        });
    }
    for (int i = 0; i < 15; i++) {
        spawn((struct node) {
            .type = ray, "ray",
                .x = 555 - rand() % 345, .y = 300, .sx = 14, .z = 333 - rand() % 345,
                .c = blue
        });
    }
};

void save() {
    FILE* fptr = fopen("save_nr", "wb");
    if (fptr) fwrite(&s, sizeof(s), 1, fptr);
    fclose(fptr);
}
void reset(int x, int y, char round) { s = def; init(x, y); s.round = round; }

void process(float dt) {
    char score = 0;
    for (int i = 0; i < count; i++) {
        if (!s.scene[i].is_spawned) continue;
        if (s.scene[i].type == leaf && rand() % 12 == 8) {
            s.scene[i].y += 2 - rand() % 5;
            s.scene[i].x += 2 - rand() % 5;
        }
        if (s.scene[i].type == leaf && rand() % 115 == 0) delete(i);
        if (s.scene[i].type == button && s.is_mouse) {
            if (
                len(
                    (struct v2) {
               s.mx- s.scene[i].x, s.my- s.scene[i].y
            }
                ) < s.scene[i].sx) {
                if (!s.scene[i].ba) {
                    s.scene[i].ba = 1;
                    printf("BT %i \n", i);
                    s.channel = s.scene[i].bb;
                    for (int j = 0; j < count; j++) {
                        if (!s.scene[j].is_spawned) continue;
                        if (
                            s.scene[j].type == button &&
                            s.scene[j].group == s.scene[i].group &&
                            i!=j
                            )
                        {
                            s.scene[j].ba = 0;
                        }
                    }

                }
            }
        }
        if (s.scene[i].type == TA) {
            score++;
            if(length(sub_v3(
                (struct v3){s.scene[s.cam1].x,s.scene[s.cam1].y,s.scene[s.cam1].z },
                (struct v3){s.scene[i].x,s.scene[i].y,s.scene[i].z }
            ))<33.) {
                s.scene[i].is_spawned=0;
                score--;
                s.score++;
                printf("\n~~~");
            }
        }
    }
    if (!score) reset(16 + s.round * 32, 16 + s.round * 16, s.round + 1);
    if ((s.score+s.round*5) == SCORE) s.channel = 5;
    s.scene[s.cam1].y += .07;
    if (s.scene[s.cam1].y > 278) s.scene[s.cam1].y = 278;
    s.frames++;
}

void clear(struct frame f) {
    for (int i = 0; i < f.width * f.height; i++) {
        f.pixels[0 + i * 4] = 123;
        f.pixels[1 + i * 4] = 123;
        f.pixels[2 + i * 4] = 123;
        f.pixels[3 + i * 4] = 123;
    }
}

static HDC device_context, frame_device_context;
HFONT font;
void text(char* t, float x, float y, int s) {
    SelectObject(frame_device_context, font);
    SetTextColor(frame_device_context, RGB(123, 255, 123));
    SetBkMode(frame_device_context, 2);
    SetBkColor(frame_device_context, RGB(11, 11, 11));
    RECT r = { x, frame.height-y, x+s, frame.height-y+s };
    DrawTextA(frame_device_context, t, -1, &r, 0);
}

void draw_mesh(struct frame f, int id, struct v3 t, struct v3 r, struct v3 sc, struct m4 VP) {
    struct tf inst = { .p = t, .s = sc, .r = r };
    struct xform X = xform_build(inst);

    struct v3 anchor;
    if (trans_cam(t, VP, f.width, f.height, &anchor))
        point(f, (int)anchor.x, (int)anchor.y, blue);

    float fov_rad = 60.0f * 3.14159265f / 180.0f;
    float focal_px = (1.0f / tanf(fov_rad * 0.5f)) * ((float)f.height * 0.5f);

    struct node* cam = &s.scene[s.cam1];
    struct m3 cam_R = angle_rot((struct v3) { cam->rx, cam->ry, cam->rz });
    struct v3 fwd = m3_forward(cam_R);
    struct v3 cam_pos = { cam->x, cam->y, cam->z };

    for (int i = 0; i < count; i++) {
        if (!s.scene[i].is_spawned) continue;
        if (s.scene[i].at != id || !s.scene[i].is_attached) continue;

        struct v3 local = { s.scene[i].x, s.scene[i].y, s.scene[i].z };
        struct v3 world = xform_apply(X, local);

        if (s.scene[i].type == tpoint) {
            struct v3 sp;
            if (trans_cam(world, VP, f.width, f.height, &sp))
                point(f, (int)sp.x, (int)sp.y, s.scene[i].c);
        }
        else if (s.scene[i].type == edge) {
            struct node* a = &s.scene[s.scene[i].ia];
            struct node* b = &s.scene[s.scene[i].ib];
            struct v3 wA = xform_apply(X, (struct v3) { a->x, a->y, a->z });
            struct v3 wB = xform_apply(X, (struct v3) { b->x, b->y, b->z });
            struct v3 sA, sB;
            if (trans_cam(wA, VP, f.width, f.height, &sA) &&
                trans_cam(wB, VP, f.width, f.height, &sB)) {
                line(f, (struct v2) { sA.x, sA.y }, (struct v2) { sB.x, sB.y },
                    (struct v2) {
                    0, 0
                }, s.scene[i].c, 0.0f);
            }
        }
        else if (s.scene[i].type == ring) {
            struct v3 sp;
            if (trans_cam(world, VP, f.width, f.height, &sp)) {
                double world_r = s.scene[i].sx * X.s.x;
                struct v3 rel = { world.x - cam_pos.x,
                                  world.y - cam_pos.y,
                                  world.z - cam_pos.z };
                double view_z = dot(rel, fwd);
                if (view_z > 0.1 && world_r > 0.1) {
                    double screen_r = world_r * focal_px / view_z;
                    ring2(f, (struct v2) { sp.x, sp.y }, s.scene[i].c, screen_r / 3.);
                }
            }
        }
        else if (s.scene[i].type == tpoly) {
            struct node* a = &s.scene[s.scene[i].ia];
            struct node* b = &s.scene[s.scene[i].ib];
            struct node* c = &s.scene[s.scene[i].ic];
            struct v3 wA = xform_apply(X, (struct v3) { a->x, a->y, a->z });
            struct v3 wB = xform_apply(X, (struct v3) { b->x, b->y, b->z });
            struct v3 wC = xform_apply(X, (struct v3) { c->x, c->y, c->z });
            struct v3 sA, sB, sC;
            if (trans_cam(wA, VP, f.width, f.height, &sA) &&
                trans_cam(wB, VP, f.width, f.height, &sB) &&
                trans_cam(wC, VP, f.width, f.height, &sC)) {
                tri(f, (struct v2) { sA.x, sA.y },
                    (struct v2) {
                    sB.x, sB.y
                },
                    (struct v2) {
                    sC.x, sC.y
                },
                    (struct v2) {
                    0, 0
                }, s.scene[i].c, 0.0f);
            }
        }
    }
}

void paint(struct frame f) {

    if (s.is_mouse) {
        for (int y = 0; y < f.height; y++)
            for (int x = 0; x < f.width; x++)
                point(f, x, y, blue);
    }
    if (s.channel == 4) {
        int c, ch[64];
        double t;
        struct v3 h;
        struct ray r;
        for (int i = 0; i < count; i++) {}
        for (int y = 0; y < f.height; y++)
            for (int x = 0; x < f.width; x++) { 
                 t = ray_plane(
                    (struct ray){ (struct v3) { x,y,100 },  (struct v3) { 0,0,-1 }},
                    (struct v3) { 0,0,-256 },
                    (struct v3) { 0,0,-1 }
                );
                 if (t > 0) { 
                     h = ray_at(
                         (struct ray){ (struct v3) { x,y,100 },  (struct v3) { 0,0,-1 }},
                         t
                         );
                     point(f, x, y, (struct color){ 0, h.x*5, h.y*7., 255 });
                 }
            }
    }

    if (s.channel == 5) {
        // 1. Gather active camera node states
        struct node* cam = &s.scene[s.cam1];
        struct v3 cam_pos = { cam->x, cam->y, cam->z };

        // 2. Derive current camera perspective matrix directions (Basis vectors)
        struct m3 R = angle_rot((struct v3) { cam->rx, cam->ry, cam->rz });
        struct v3 u = m3_right(R);
        struct v3 v = m3_up(R);
        struct v3 fwd = m3_forward(R);
        struct v3 w = { -fwd.x, -fwd.y, -fwd.z };

        // 3. Compute frame layout specs
        float aspect = (float)f.width / (float)f.height;

        // --- SMALL SPHERE CACHE ---
        // Pre-filter active spheres to avoid scanning 23,456 slots per pixel
        struct node* sphere_cache[256]; 
        int sphere_cache_count = 0;
        for (int i = 0; i < count; i++) {
            if (s.scene[i].is_spawned && (s.scene[i].type == sphere)) {
                sphere_cache[sphere_cache_count++] = &s.scene[i];
                if (sphere_cache_count >= 256) break; // Keep cache safe
            }
        }

        // 4. Trace rays per pixel on the output frame buffer
        for (int y = 0; y < f.height; y++) {
            for (int x = 0; x < f.width; x++) {

                // Build the specific 3D viewing ray passing through screen window pixel (x, y)
                struct ray viewing_ray = path(cam_pos, u, v, w, s.fov, aspect, x, y, f.width, f.height);

                double t_closest = 1e30; // Initialize tracking value representing infinity
                int hit_type = 0;        // 0 = sky/nothing, 1 = plane, 2 = sphere
                double t_final = -1.0;
                struct color sphere_hit_color = green;

                // Loop ONLY through pre-cached active spheres
                for (int i = 0; i < sphere_cache_count; i++) {
                    struct node* n = sphere_cache[i];
                    struct v3 pos = { n->x, n->y, n->z };
                    double radius = n->sx;

                    double t_s = ray_sphere(viewing_ray, pos, radius);
                    if (t_s >= 0.0 && t_s < t_closest) {
                        t_closest = t_s;
                        t_final = t_s;
                        hit_type = 2;
                        sphere_hit_color = n->c;
                    }
                }

                // Test intersection against the Floor Plane
                struct v3 plane_pos = { 0.0, 280.0, 0.0 };
                struct v3 plane_normal = { 0.0, 1.0, 0.0 };
                double t_p = ray_plane(viewing_ray, plane_pos, plane_normal);
                if (t_p >= 0.0 && t_p < t_closest) {
                    t_closest = t_p;
                    t_final = t_p;
                    hit_type = 1;
                }

                // Shading logic based on the closest object encountered
                if (hit_type == 2) {
                    point(f, x, y, sphere_hit_color);
                } 
                else if (hit_type == 1) {
                    struct v3 hit_pos = ray_at(viewing_ray, t_final);

                    // Checkerboard floor tile mapping calculation
                    char grid_pattern = ((int)(hit_pos.x * 0.005) + (int)(hit_pos.z * 0.005)) & 1;
                    struct color floor_color = grid_pattern ? orange : cyan;

                    point(f, x, y, floor_color);
                }
            }
        }
    }



    if (s.channel == 1) {
        for (int y = 0; y < f.height; y++)
            for (int x = 0; x < f.width; x++)
                point(f, x, y, green);
    }
    if (s.channel == 2) {
        struct ray rr = { (struct v3) { 0,0,0 }, (struct v3) { 0,0,1 } };
        for (int y = 0; y < f.height; y++)
            for (int x = 0; x < f.width; x++)
                point(f, x, y, (struct color) { 0, query(rr) * 255, 0, 0, 255, 0 });
    }

    struct node* cam = &s.scene[s.cam1];
    struct m3 R = angle_rot((struct v3) { cam->rx, cam->ry, cam->rz });
    struct v3 cam_pos = { cam->x, cam->y, cam->z };
    struct v3 u = m3_right(R);
    struct v3 v = m3_up(R);
    struct v3 fwd = m3_forward(R);
    struct v3 w = { -fwd.x, -fwd.y, -fwd.z };
   
    float aspect = (float)f.width / (float)f.height;
    struct m4 V = view(cam_pos, u, v, w);
    struct m4 P = proj(s.fov, aspect, 0.01f, 10000.0f);
    struct m4 VP = m4_mul(P, V);

    float fov_rad = s.fov * 3.14159265f / 180.0f;
    float focal_px = (1.0f / tanf(fov_rad * 0.5f)) * ((float)f.height * 0.5f);

    for (int i = 0; i < count; i++) {
        if (!s.scene[i].is_spawned) continue;
        if (s.scene[i].type == cam) continue;
        if (s.scene[i].channel != s.channel) continue;
        if (s.scene[i].type == ring|| s.scene[i].type == TA) {
            struct v3 wc = { s.scene[i].x, s.scene[i].y, s.scene[i].z };
            struct v3 sp;
            if (trans_cam(wc, VP, f.width, f.height, &sp)) {
                double world_r = s.scene[i].sx;
                struct v3 rel = { wc.x - cam_pos.x, wc.y - cam_pos.y, wc.z - cam_pos.z };
                double view_z = dot(rel, fwd);
                if (view_z > 0.1 && world_r > 0.1) {
                    double screen_r = world_r * focal_px / view_z;
                    if (screen_r > 0.5 && screen_r < 2048.0)
                        ring2(f, (struct v2) { sp.x, sp.y }, s.scene[i].c, (float)screen_r);
                    if (s.scene[i].type == TA) { text("*", sp.x+8, sp.y+4, 16); }
                }
            }
        }
        else if (s.scene[i].type == ttri) {
            struct v2 pivot = { s.scene[i].x, s.scene[i].y };
            struct v2 av = rot_or((struct v2) { pivot.x - s.scene[i].sx / 2 * 2, pivot.y }, pivot, s.scene[i].rx);
            struct v2 bv = rot_or((struct v2) { pivot.x + s.scene[i].sx / 2 * 2, pivot.y }, pivot, s.scene[i].rx);
            struct v2 cv = rot_or((struct v2) { pivot.x, pivot.y + 3 * s.scene[i].sx }, pivot, s.scene[i].rx);
            struct v3 wA = { av.x, av.y, 0 };
            struct v3 wB = { bv.x, bv.y, 0 };
            struct v3 wC = { cv.x, cv.y, 0 };
            struct v3 sA, sB, sC;
            if (trans_cam(wA, VP, f.width, f.height, &sA) &&
                trans_cam(wB, VP, f.width, f.height, &sB) &&
                trans_cam(wC, VP, f.width, f.height, &sC)) {
                tri(f, (struct v2) { sA.x, sA.y },
                    (struct v2) {
                    sB.x, sB.y
                },
                    (struct v2) {
                    sC.x, sC.y
                },
                    (struct v2) {
                    0, 0
                }, s.scene[i].c, 0.0f);
            }
        }
        else if (s.scene[i].type == instance) {
            draw_mesh(f, s.scene[i].ia,
                (struct v3) {
                s.scene[i].x, s.scene[i].y, s.scene[i].z
            },
                (struct v3) {
                s.scene[i].rx, s.scene[i].ry, s.scene[i].rz
            },
                (struct v3) {
                s.scene[i].sx, s.scene[i].sy, s.scene[i].sz
            },
                VP);
        }

        struct v3 world = { s.scene[i].x, s.scene[i].y, s.scene[i].z };
        struct v3 screen;
        if (trans_cam(world, VP, f.width, f.height, &screen))
            point(f, (int)screen.x, (int)screen.y, s.scene[i].c);
    }

    if (s.is_mouse) {
        for (int i = 0; i < count; i++) {
            if (!s.scene[i].is_spawned) continue;
            if (s.scene[i].channel != ifc) continue;
            ring2(f, (struct v2) { s.scene[i].x, s.scene[i].y }, s.scene[i].c, s.scene[i].sx);
            if (s.scene[i].ba)
                ring2(f, (struct v2) { s.scene[i].x, s.scene[i].y }, s.scene[i].c, s.scene[i].sx / 2);
        }
    }

    for (int i = 0; i < 64*64; i++) {
        point(f, i / 64, i % 64, (struct color) { s.atlas[i].b, s.atlas[i].g, s.atlas[i].r });
    }


    char str[64]; sprintf(str, "Hi! %i/:%i\n f:%ik \n Score: %i/%i",
        count, s.spawned, s.frames / 1000, s.score+s.round*5, SCORE);
    text(str, 0, frame.height, 128);
}

static BITMAPINFO frame_bitmap_info;
static HBITMAP frame_bitmap;
static PAINTSTRUCT ps;
static WNDCLASS window_class;
static HWND window_handle;
MSG msg;
LRESULT CALLBACK wpm(HWND window_handle,
    UINT message, WPARAM wParam, LPARAM lParam) {

    int x = LOWORD(lParam);
    int y = frame.height - HIWORD(lParam);

    if (message == WM_KEYDOWN && wParam == 'R') reset(16, 16, 0);
    if (message == WM_KEYDOWN && wParam == 'L') load();
    if (message == WM_KEYDOWN && wParam == 'J') save();
    if (message == WM_KEYDOWN && wParam == 'E') {
        struct node* c = &s.scene[s.cam1];
        struct m3 R = angle_rot((struct v3) { c->rx, c->ry, c->rz });
        struct v3 fwd = m3_forward(R);
        c->x += fwd.x * 1111.; c->y += fwd.y * 1111.; c->z += fwd.z * 1111.;
    }
    if (message == WM_KEYDOWN && wParam == VK_SHIFT) s.speed=1;
    if (message == WM_KEYUP && wParam == VK_SHIFT) s.speed=0;
    if (message == WM_KEYDOWN && wParam == 'T') {
        s.channel++; s.channel %= 3;
    }
    if (message == WM_KEYDOWN && wParam == VK_ESCAPE) { s.quit = 1; }
    if (message == WM_KEYDOWN && wParam == VK_TAB) { ShowCursor(TRUE); s.is_mouse = 1 ; }
    if (message == WM_KEYUP && wParam == VK_TAB) { 
        while (ShowCursor(FALSE) >= 0);
        s.is_mouse = 0;
        RECT rc;

        GetClientRect(window_handle, &rc);
           POINT center = { rc.right / 2, rc.bottom / 2 };
            ClientToScreen(window_handle, &center);
            SetCursorPos(center.x, center.y);
    }
    if (message == WM_KEYDOWN && wParam == 'G') { 
        ShowCursor(FALSE);
        s.is_mouse = 1;
    }

    switch (message) {
    case WM_QUIT: {} break;
    case WM_DESTROY: {
        s.quit = 1;
    } break;
    case WM_MOUSEMOVE: {
        s.mx = x;
        s.my = y;
        if (!(GetAsyncKeyState('F') & 0x8000)) break;   /* F held? */
        if (s.channel) break;
        reset(x, y, 0);   /* reset scene at cursor */
    } break;
    case WM_RBUTTONDOWN: {s.fov /= 4.;  } break;
    case WM_RBUTTONUP: {s.fov *= 4.;  } break;
    case WM_PAINT: {
        device_context = BeginPaint(window_handle, &ps);
        clear(frame);
        paint(frame);
        BitBlt(device_context,
            ps.rcPaint.left, ps.rcPaint.top,
            ps.rcPaint.right - ps.rcPaint.left,
            ps.rcPaint.bottom - ps.rcPaint.top,
            frame_device_context,
            ps.rcPaint.left, ps.rcPaint.top,
            SRCCOPY);
        EndPaint(window_handle, &ps);
    } break;

    case WM_SIZE: {
        frame_bitmap_info.bmiHeader.biWidth = LOWORD(lParam);
        frame_bitmap_info.bmiHeader.biHeight = HIWORD(lParam);

        if (frame_bitmap) DeleteObject(frame_bitmap);
        frame_bitmap = CreateDIBSection(NULL, &frame_bitmap_info, DIB_RGB_COLORS, (void**)&frame.pixels, 0, 0);
        SelectObject(frame_device_context, frame_bitmap);

        frame.width = LOWORD(lParam);
        frame.height = HIWORD(lParam);
    } break;

    default: {
        return DefWindowProc(window_handle, message, wParam, lParam);
    }
    }
    return 0;
}

HANDLE hConsole;
HWND consoleWindow;
void console() {
    FILE* conin = stdin;
    FILE* conout = stdout;
    FILE* conerr = stderr;
    AllocConsole();
    hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    freopen_s(&conin, "CONIN$", "r", stdin);
    freopen_s(&conout, "CONOUT$", "w", stdout);
    freopen_s(&conerr, "CONOUT$", "w", stderr);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
    PSTR pCmdLine, int nCmdShow) {

    window_class.lpfnWndProc = wpm;
    window_class.hInstance = hInstance;
    window_class.lpszClassName = "My Window Class";
    window_class.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClass(&window_class);

    frame_bitmap_info.bmiHeader.biSize = sizeof(frame_bitmap_info.bmiHeader);
    frame_bitmap_info.bmiHeader.biPlanes = 1;
    frame_bitmap_info.bmiHeader.biBitCount = 32;
    frame_bitmap_info.bmiHeader.biCompression = BI_RGB;
    frame_device_context = CreateCompatibleDC(0);
    window_handle = CreateWindow("My Window Class", L"snry template", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        24, 24, 789, 345, NULL, NULL, hInstance, NULL);
    if (window_handle == NULL) { return -1; }

    font = CreateFont(16, 0, 0, 0, FW_NORMAL, 0, 0, 0,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
        DEFAULT_PITCH, L"Consolas");

    console();
    consoleWindow = GetConsoleWindow();
    SetWindowPos(consoleWindow, 0, 33, 432, 512, 256, 0);
    SetForegroundWindow(window_handle);
    init(16, 16);

    ShowCursor(FALSE);
    SetConsoleOutputCP(CP_UTF8);

    HMODULE hModule = GetModuleHandle(NULL);
    HRSRC hResInfo = FindResource(hModule, MAKEINTRESOURCE(IDR_TXT1), L"txt");
    HGLOBAL hResData = LoadResource(hModule, hResInfo);
    char* pData = (char*)LockResource(hResData);
    DWORD dataSize = SizeofResource(hModule, hResInfo);
    printf(pData);
    DWORD charsWritten;

    while (!s.quit) {
        double last = s.time;
        s.time = GetTickCount64();
        struct node* c = &s.scene[s.cam1];
        double dt = 0.016;
        double move = 5.0 * dt * (1+s.speed*3);
        double turn = 1.5 * dt;
        if (GetForegroundWindow() == window_handle) {

            RECT rc;
            if (GetClientRect(window_handle, &rc) && rc.right > 0 && rc.bottom > 0) {
                POINT center = { rc.right / 2, rc.bottom / 2 };
                ClientToScreen(window_handle, &center);

                POINT p;
                if (GetCursorPos(&p) && !(GetAsyncKeyState('F') & 0x8000)) {
                    int dx = p.x - center.x;
                    int dy = p.y - center.y;

                    if ((dx != 0 || dy != 0) && !s.is_mouse) {
                        double sens = 0.0025*s.fov/60.;   /* rad per pixel */
                        c->ry += dx * sens;
                        c->rx -= dy * sens;     /* DIB Y grows down */

                        if (c->rx < -1.5) c->rx = -1.5;
                        if (c->rx > 1.5) c->rx = 1.5;
                       SetCursorPos(center.x, center.y);
                    }
                }
            }
        }

        /* --- Build camera basis --- */
        struct m3 R = angle_rot((struct v3) { c->rx, c->ry, c->rz });
        struct v3 fwd = m3_forward(R);
        struct v3 rgt = m3_right(R);
        struct v3 upv = m3_up(R);

        if (GetAsyncKeyState('W') & 0x8000) {
            c->x += fwd.x * move; c->y += fwd.y * move; c->z += fwd.z * move;
        }
        if (GetAsyncKeyState('S') & 0x8000) {
            c->x -= fwd.x * move; c->y -= fwd.y * move; c->z -= fwd.z * move;
        }
        if (GetAsyncKeyState('A') & 0x8000) {
            c->x -= rgt.x * move; c->y -= rgt.y * move; c->z -= rgt.z * move;
        }
        if (GetAsyncKeyState('D') & 0x8000) {
            c->x += rgt.x * move; c->y += rgt.y * move; c->z += rgt.z * move;
        }
        if (GetAsyncKeyState('Q') & 0x8000) {
            c->x += upv.x * move; c->y += upv.y * move; c->z -= upv.z * move;
        }
        if (GetAsyncKeyState(VK_SPACE) & 0x8000) {
            c->x -= upv.x * move; c->y -= upv.y * move; c->z -= upv.z * move;
        }
        if (s.scene[s.cam1].y > 278) s.scene[s.cam1].y = 278;
        process(s.time - last);

        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessage(&msg);
        }

        InvalidateRect(window_handle, NULL, FALSE);
        UpdateWindow(window_handle);

    }
    return 0;
}