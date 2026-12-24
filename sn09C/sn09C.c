
#define _CRT_SECURE_NO_WARNINGS
#include <winsock2.h>
#include <windows.h>
#include <math.h>
#include <dwmapi.h>
#include <mmsystem.h>
#include <ws2tcpip.h>
#include <stdio.h>
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "dwmapi.lib")
                        
#define max(a,b) (((a) > (b)) ? (a) : (b))
#define SCORE 18
#define count 1234
#define sq 123456
#define seed 1
#define cyan (struct color){0,111,111,255}
#define red (struct color){255,0,0,255}
#define green (struct color){0,111,0,255}
#define blue (struct color){0,0,111,255}
#define orange (struct color){255,111,111,255}
#define white (struct color){255,255,255,255}
HMIDIOUT hMidiOut, m2;
HMIDIIN  hMidiIn;

struct v2 { double x, y; };
struct rect { struct v2 a, b; };
struct color { unsigned char r, g, b, ar, ag, ab; };
struct pixel { char r, g, b, a; };
enum type {};
struct action { char name[4]; float a; };
struct seq { struct action a[sq]; int c; };
struct frame { int width; int height; unsigned char* pixels; } frame, f2;
struct node {
    char name[8], type, is_spawned, is_attached, is_la, is_lb, is_path, channel, depth;
    double x, y, r, s; struct color c;
    int at, ia, ib, path;
};
struct tool { char id, mat_id, ch; double x, y, r, s; struct v2 ra, rb; struct color c; int counter; char mat[8]; };
struct group { int id[count], len; };
struct state {
    LARGE_INTEGER freq, start, end;
    struct node scene[count];
    int nodes, frames, spawned, mx, my, look_x, look_y;
    char quit, channel, score, round, is_mouse, is_text;
    int  select, fov, speed, control, tool;
    double time, frame, dx, dy;
    struct seq seq;
    struct tool t, tb;
    char msg[256];
    int msg_len;
    char bin[1234567];
};
struct seq seq_buff, seq_empty;
struct state s, def;

void paint(struct frame f);

char tools[16][8] = {
    "select",
    "pixel",
    "path",
    "circle",
    "bucket",
    "sample",
    "pick",
    "spawn",
    "sa",
    "sb",
    "res",
    "mat"
};
char mat[18][8] = {
    "plain",
    "erase",
    "noise"
};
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
    float d = dist(v, c);
    if (d < r) return d;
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
    return (struct v2) { a.x + o.x, a.y + o.y };
}
float rot2(struct v2 a, struct v2 b) { return atan2(a.x - b.x, b.y - a.y); }

struct v2 forward(float r) {
    return rot_or((struct v2) { 0, 1 }, (struct v2) { 0, 0 }, r);
}
struct v2 right(float r) {
    return rot_or((struct v2) { 1, 0 }, (struct v2) { 0, 0 }, r);
}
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
int get_name(int start, char* n) {
    start += 1;
    for (int i = 0; i < count; i++) {
        int p = (i + start) % count;
        if (!strcmp(n, s.scene[p].name)) { printf("%i\n", p); return p; }
    }
};
int spawn(struct node n) {
    int sl = slot();
    if (sl == -1) return sl;
    n.is_spawned = 1;
    s.scene[sl] = n;
    s.spawned++;
    s.nodes++;
    return sl;
}
/* low-level writer: applies one pixel's worth of color at a given coverage */
static void point_px(struct frame f, int x, int y, struct color c, float cov) {
    if (x < 0 || x >= f.width || y < 0 || y >= f.height) return;
    if (cov <= 0.0f) return;
    if (cov > 1.0f) cov = 1.0f;
    int i = (x + y * f.width) * 4;

    if (!strcmp("plain", mat[s.t.mat_id])) {
        int cg = c.g + f.pixels[1 + i]; if (cg > 255) cg = 255;
        int cr = c.r + f.pixels[1 + i]; if (cr > 255) cr = 255;
        int cb = c.r + f.pixels[1 + i]; if (cb > 255) cb = 255;
        f.pixels[0 + i] += c.b;
        f.pixels[1 + i] = cg;
        f.pixels[2 + i] += c.r;
        if (s.round) f.pixels[2 + i] = cr;
        f.pixels[3 + i] += (int)(c.ar * cov);     /* alpha scaled by coverage */
    }
    if (!strcmp("erase", mat[s.t.mat_id])) {
        float k = 1.0f - cov;
        f.pixels[0 + i] = (unsigned char)(f.pixels[0 + i] * k);
        f.pixels[1 + i] = (unsigned char)(f.pixels[1 + i] * k);
        f.pixels[2 + i] = (unsigned char)(f.pixels[2 + i] * k);
        f.pixels[3 + i] = (unsigned char)(f.pixels[3 + i] * k);
    }
    if (!strcmp("noise", mat[s.t.mat_id])) {
        f.pixels[1 + i] = rand() % 255;
        f.pixels[0 + i] = 0;
        f.pixels[2 + i] = 0;
        f.pixels[3 + i] = (unsigned char)(222 * cov);
    }
}

void point(struct frame f, float x, float y, struct color c) {
    x += (float)s.dx;
    y += (float)s.dy;
    int   ix = (int)floorf(x);
    int   iy = (int)floorf(y);
    float fx = x - (float)ix;
    float fy = y - (float)iy;

    point_px(f, ix, iy, c, (1.0f - fx) * (1.0f - fy));
    point_px(f, ix + 1, iy, c, fx * (1.0f - fy));
    point_px(f, ix, iy + 1, c, (1.0f - fx) * fy);
    point_px(f, ix + 1, iy + 1, c, fx * fy);
}
void ring(struct frame f, struct v2 o, struct color c, float radius) {
    for (int i = 0; i < 77; i++) {
        int x = o.x + (int)(radius * cos(i/3.));
        int y = o.y + (int)(radius * sin(i/3.));
        point(f, x, y, c);
    }
}
void circle(struct frame f, struct v2 o, struct color c, float radius) {
    for (int i = 1; i < 4; i++) {
        ring(f, o, c, radius / i);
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
void line_ab(struct frame f, struct v2 a, struct v2 b,struct color c) {
    int d = dist(a, b);
    if (d > 1333) d = 1333;
    for (int i = 0; i <= d; i++) {
        point(f,
            lerp(a.x, b.x, i / (float)d),
            lerp(a.y, b.y, i / (float)d), c);
    }
}
void seq(struct action a) {
    s.seq.a[s.seq.c] = a; s.seq.c++;
}

void load() {
    FILE* fptr = fopen("save_nr", "rb");
    fread(&s, sizeof(s), 1, fptr);
    fclose(fptr);
    QueryPerformanceFrequency(&s.freq);
    QueryPerformanceCounter(&s.end);
    s.start.QuadPart = s.end.QuadPart -
        (LONGLONG)(s.time * (double)s.freq.QuadPart);
}
void logg(char c, float a) {
    s.seq.a[s.seq.c].name[0] = c;
    s.seq.a[s.seq.c].a = a;
    s.seq.c++;
    char i[128];
    sprintf(i, "%c %f\n", c, a);
    strcpy(s.bin, i);
}
void channel(char c) {
    s.channel = c;
    midiOutReset(m2);
    midiOutReset(hMidiOut);
};
void tool() {
    if (s.seq.c >= sq) return;
    if (!strcmp("pixel", tools[s.t.id])) {
        point(f2, s.t.x - s.dx, s.t.y - s.dy, s.t.c);
        logg('x', s.t.x);
        logg('y', s.t.y);
        logg('p', 0.);
   //   printf("PX %i", s.t.x);

    }
    if (!strcmp("select", tools[s.t.id])) {
        logg('e', s.select);
        //  printf("SA");

    }
    if (!strcmp("res", tools[s.t.id])) {
        logg('r', s.select);
        s.t.counter = 0;
        //  printf("SA");

    }
    if (!strcmp("sa", tools[s.t.id])) {
        logg('x', s.t.x);
        logg('y', s.t.y);
        logg('a', 0.);
        s.t.ra.x = s.t.x;
        s.t.ra.y = s.t.y;
      //  printf("SA");

    }
    if (!strcmp("sb", tools[s.t.id])) {
        logg('x', s.t.x);
        logg('y', s.t.y);
        logg('b', 0.);
        s.t.rb.x = s.t.x;
        s.t.rb.y = s.t.y;
       // printf("SB");
    }
    if (!strcmp("path", tools[s.t.id])) {
        logg('x', s.t.x);
        logg('y', s.t.y);
        logg('t', 0.);
        if (s.t.counter) {
            line_ab(f2, (struct v2) { s.t.x - s.dx, s.t.y- s.dy },
                (struct v2) { s.tb.x - s.dx, s.tb.y- s.dy }, s.t.c);
        }
        s.tb.x = s.t.x;
        s.tb.y = s.t.y;
        s.t.counter++;
    }
    if (!strcmp("bucket", tools[s.t.id])) {}
    if (!strcmp("ring", tools[s.t.id])) {}
    if (!strcmp("mat", tools[s.t.id])) {
        s.t.mat_id++; s.t.mat_id %= 3;
        logg('m', s.t.mat_id);
    }
    if (!strcmp("circle", tools[s.t.id])) {
        logg('x', s.t.x);
        logg('y', s.t.y);
        logg('c', 0.);
        for (int i = 0; i < f2.width; i++) {
            if (i>s.t.x - s.dx+32||i<s.t.x+s.dx-32) continue;
            for (int j = 0; j < f2.height; j++) {
                if (j>s.t.y - s.dy+32||j<s.t.y+s.dy-32) continue;
                if (dist((struct v2) { s.t.x - s.dx, s.t.y - s.dy },
                    (struct v2) { i, j })<32)
                point(f2, i, j, s.t.c);
            }
        }
    }
    if (!strcmp("pick", tools[s.t.id])) {
        int x = s.t.x + s.dx;
        int y = s.t.y + s.dy;
        s.t.c.r = frame.pixels[2 + (x + y * frame.width) * 4];
        s.t.c.g = frame.pixels[1 + (x + y * frame.width) * 4];
        s.t.c.b = frame.pixels[0 + (x + y * frame.width) * 4];
        s.t.c.ab = frame.pixels[4 + (x + y * frame.width) * 4];
        logg('x', s.t.x);
        logg('y', s.t.y);
        logg('k', 0.);
    //    printf("PICK %i", s.t.c.r);
    }
    if (!strcmp("spawn", tools[s.t.id])) {
        logg('x', s.t.x);
        logg('y', s.t.y);
        logg('l', s.t.s);
        logg('h', s.t.ch);
        logg('w', 0.);

        int id =  spawn(s.scene[s.select]);
        if (s.select == 0) { strcpy(s.scene[id].name, "gem3"); s.scene[id].c = green; s.scene[id].s = 3;  }
        s.scene[id].x = s.t.x;
        s.scene[id].y = s.t.y;
        if (!strcmp(s.scene[id].name, "note"))
        s.scene[id].s = s.t.s;
        s.scene[id].channel = s.t.ch;
    }
    if (!strcmp("sample", tools[s.t.id])) {
        int w = s.t.rb.x - s.t.ra.x;
        int h = s.t.rb.y - s.t.ra.y;
        for (int i = 0; i < w; i++) {
            for (int j = 0; j < h; j++) {
                point(f2, i + s.t.x - s.dx, j + s.t.y - s.dy, (struct color) {
                    f2.pixels[2 + (i + (int)s.t.ra.x + (j + (int)s.t.ra.y) * f2.width) * 4],
                        f2.pixels[1 + (i + (int)s.t.ra.x + (j + (int)s.t.ra.y) * f2.width) * 4],
                        f2.pixels[0 + (i + (int)s.t.ra.x + (j + (int)s.t.ra.y) * f2.width) * 4],
                        f2.pixels[3 + (i + (int)s.t.ra.x + (j + (int)s.t.ra.y) * f2.width) * 4],
                });
            }
        }
        logg('x', s.t.x);
        logg('y', s.t.y);
        logg('s', 0.);
    //    printf("SAM %i", s.t.c.r);

    }
    //seq((struct action) { "gem", s.t.x, s.t.y });
};
void init(int q, int w) {

    srand(seed);
    s.t.c = white;
    s.t.s = 3;
    s.t.id = 1;
    f2.width = 12345;
    f2.height = 1024;
    free(f2.pixels);
    f2.pixels = malloc(f2.width * f2.height*4);
    for (int i = 1; i < 13; i++) {
        spawn((struct node) {
            "char", .x = 234 + rand() % 128,
                .y = 32 + rand() % 64,
                .s = 4,
                .c = green,
                .r = (rand() % 123) / 22.
        });
    }
    for (int i = 1; i < 13; i++) {
        spawn((struct node) {
            "dirt", .x = 456 + rand() % 128,
                .y = 111 + rand() % 128,
                .s = 3 + rand() % 34,
                .c = orange
        });
    }
    for (int i = 1; i < 13; i++) {
        spawn((struct node) {
            "pool", .x = 436 + rand() % 128,
                .y = 111 + rand() % 128,
                .s = 3 + rand() % 24,
                .c = cyan
        });
    }
    for (int i = 0; i < 3; i++) {
        spawn((struct node) {
            "tower", .x = 456 + rand() % 128,
                .y = 111 + rand() % 128,
                .s = 11 + rand() % 5,
                .c = red
        });
    }
    for (int i = 1; i < 11; i++) {
        spawn((struct node) {
            "gem", .x = i,
                .y = 78 +
                sin(i / 333.) * 111. +
                sin(i / 31.) *
                sin(i / 41.) *
                sin(i / 1177.) *
                31.,
                .s = 4,
                .c = blue
        });
    }
    for (int i = 1; i < 12; i++) {
        spawn((struct node) {
            "gem", .x = i * 2,
                .y = 78 +
                sin(1.8 + i / 233.) * 111. +
                sin(i / 3.) *
                sin(i / 1.) *
                sin(i / 1117.) *
                31.,
                .s = 3,
                .c = cyan
        });
    }
    spawn((struct node) { "gem2", .x = 11, .y = 11, .s = 3, .c = orange });
    spawn((struct node) { "gem3", .x = 21, .y = 11, .s = 3, .c = green });
    spawn((struct node) { "hole", .x = 31, .y = 11, .s = 4, .c = cyan });
    spawn((struct node) { "note", .x = 41, .y = 11, .s = 4, .c = cyan });
    spawn((struct node) { "nstop", .x = 51, .y = 11, .s = 4, .c = cyan });
    midiOutShortMsg(hMidiOut, 0x000000C0 | (35 << 8));
    midiOutShortMsg(hMidiOut, 0x00000090 | (28 << 8) | (22 << 16));
    midiOutShortMsg(hMidiOut, 0x000000C0 | (89 << 8));
    midiOutShortMsg(hMidiOut, 0x00000090 | (64 << 8) | (22 << 16));
    spawn((struct node) { "nstop", .x = 1.1, .y = 28, .c = green, });
    spawn((struct node) { "nstop", .x = .4, .y = 64, .c = green, });
    for (int i = 1; i < count; i++) {
        if (!strcmp(s.scene[i].name, "char")) { s.control = i; break; }
    }

};

void save() {
    FILE* fptr = fopen("save_nr", "wb");
    FILE* f2 = fopen("scene.txt", "wb");
    if (fptr) fwrite(&s, sizeof(s), 1, fptr);
    fclose(fptr);
    printf("%s", s.bin);
    if (f2) fwrite(&s.bin, 111, 1, f2);
    fclose(f2);
}

WSADATA wsa;
SOCKET sock;
u_long nb = 1;
struct sockaddr_in addr = { 0 };
char buf[1235], is_sock;
struct sockaddr_in from;
int fromlen = sizeof(from);
struct sockaddr_in local_dest = { 0 };

void note(char ch, char t, char v) {
    midiOutShortMsg(m2, 0x00000090 | (t << 8) | (v << 16));
    midiOutShortMsg(hMidiOut, 0x00000090 | (t << 8) | (v << 16));
}

void reset(int x, int y, char round) {
    printf("\n R \n");
    seq_buff = s.seq;
    s = def;
 //   s.seq = seq_buff;
    midiOutReset(m2);
    midiOutReset(hMidiOut);
    init(x, y); s.round = round;
    for (int i = 1; i < seq_buff.c; i++) {
        if (seq_buff.a[i].name[0] == 'x') { s.t.x = seq_buff.a[i].a; }
        if (seq_buff.a[i].name[0] == 'y') { s.t.y = seq_buff.a[i].a; }
        if (seq_buff.a[i].name[0] == 'l') { s.t.s = seq_buff.a[i].a; }
        if (seq_buff.a[i].name[0] == 'h') { s.t.ch = seq_buff.a[i].a; }
        if (seq_buff.a[i].name[0] == 'p') { s.t.id = 1; tool(); }
        if (seq_buff.a[i].name[0] == 'k') { s.t.id = 6; tool(); }
        if (seq_buff.a[i].name[0] == 'a') { s.t.id = 8; tool(); }
        if (seq_buff.a[i].name[0] == 'b') { s.t.id = 9; tool(); }
        if (seq_buff.a[i].name[0] == 's') { s.t.id = 5; tool(); }
        if (seq_buff.a[i].name[0] == 't') { s.t.id = 2; tool(); }
        if (seq_buff.a[i].name[0] == 'w') { s.t.id = 7; tool(); }
        if (seq_buff.a[i].name[0] == 'c') { s.t.id = 3; tool(); }
        if (seq_buff.a[i].name[0] == 'r') { s.t.id = 10; tool(); }
        if (seq_buff.a[i].name[0] == 'm') { s.t.id = 11; tool(); }
        if (seq_buff.a[i].name[0] == 'e') { s.t.id = 0; s.select = seq_buff.a[i].a; tool(); }
        s.t.id = 1;
    }

    QueryPerformanceCounter(&s.start);
}
void query() {}

void process(float dt) {
    double last = s.time;
    s.time = (double)(s.end.QuadPart - s.start.QuadPart) * 1.0 / (double)s.freq.QuadPart;
    for (int i = 1; i < count; i++) {
        if (!s.scene[i].is_spawned) continue;
        if (!strcmp(s.scene[i].name, "note")) {
            if (s.scene[i].x< fmod(s.time,70.) && s.scene[i].x > fmod(last, 70.) &&
                s.scene[i].channel==s.channel
                )
            { 
            note(0,s.scene[i].y, s.scene[i].s);
            }
        }
        if (!strcmp(s.scene[i].name, "nstop")) {
            if (s.scene[i].x< fmod(s.time,70.) && s.scene[i].x > fmod(last, 70.) &&
                s.scene[i].channel==s.channel
                )
            {
                note(0, s.scene[i].y, 0);
            }
        }
        if (!strcmp(s.scene[i].name, "gem2")) {
        if (v2_circle(
            (struct v2) {
            s.scene[s.control].x, s.scene[s.control].y
        },
            (struct v2) {
            s.scene[i].x, s.scene[i].y
        },
            s.scene[i].s
        ))
        {
            s.scene[i].is_spawned = 0; s.score++;
            midiOutShortMsg(hMidiOut, 0x000000C0 | (10 << 8));
            midiOutShortMsg(hMidiOut, 0x00000090 | (53 << 8) | (33 << 16));
            midiOutShortMsg(m2, 0x000000C0 | (11 << 8));
            midiOutShortMsg(m2, 0x00000090 | (53 << 8) | (33 << 16));
        }
        }
        if (!strcmp(s.scene[i].name, "gem3")) {
            if (s.t.id == 7) continue;
            if (v2_circle(
                (struct v2) { s.t.x, s.t.y },
                (struct v2) {  s.scene[i].x, s.scene[i].y    },
                s.scene[i].s
            ))
            {
                s.scene[i].is_spawned = 0; s.score++;
                midiOutShortMsg(hMidiOut, 0x000000C0 | (5 << 8));
                midiOutShortMsg(hMidiOut, 0x00000090 | (82 << 8) | (33 << 16));
                midiOutShortMsg(m2, 0x000000C0 | (5 << 8));
                midiOutShortMsg(m2, 0x00000090 | (82 << 8) | (33 << 16));
            }
        }
        if (!strcmp(s.scene[i].name, "hole")) {
            if (v2_circle(  (struct v2) { s.scene[s.control].x, s.scene[s.control].y },
                (struct v2) { s.scene[i].x, s.scene[i].y }, s.scene[i].s ))
            {
                if (s.scene[s.control].y > 500)
                {
                    s.scene[s.control].y -= 520;
                    s.dy += 500;
                    s.t.y -= 500;
                    channel(s.channel-1);
                    break;
                }
                if (s.scene[s.control].y < 500)
                {
                    s.scene[s.control].y += 520;
                    s.dy -= 500;
                    s.t.y += 500;
                    channel(s.channel+1);
                }

            }
        }

    }
    while (is_sock) {
        int bytes = recvfrom(sock, buf, sizeof(buf) - 1, 0, (struct sockaddr*)&from, &fromlen);
        char ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &from.sin_addr, ip, sizeof(ip));
        unsigned short port = ntohs(from.sin_port);

        if (bytes > 0) {
            buf[bytes] = '\0';
            printf("Received %d bytes from %s:%u: %s\n", bytes, ip, port, buf);
        }
        else if (bytes == SOCKET_ERROR) { break; }
    }

    if (s.score == SCORE) {
        char r= s.round;
        r += 1; r %= 2;
        reset(1, 1, r);
        if (r == 1) {
            midiOutShortMsg(hMidiOut, 0x000000C0 | (49 << 8));
            midiOutShortMsg(hMidiOut, 0x00000090 | (56 << 8) | (44 << 16));
            midiOutShortMsg(hMidiOut, 0x00000090 | (61 << 8) | (33 << 16));
            midiOutShortMsg(hMidiOut, 0x00000090 | (63 << 8) | (22 << 16));
            midiOutShortMsg(m2, 0x000000C0 | (49 << 8));
            midiOutShortMsg(m2, 0x00000090 | (56 << 8) | (11 << 16));
            midiOutShortMsg(m2, 0x00000090 | (61 << 8) | (7 << 16));
            midiOutShortMsg(m2, 0x00000090 | (63 << 8) | (4 << 16));
        }
    }
    s.frames++;
}

void clear(struct frame f) {
    for (int i = 0; i < f.width * f.height; i++) {
        f.pixels[0 + i * 4] = 23;
        f.pixels[1 + i * 4] = 23;
        f.pixels[2 + i * 4] = 0;
        f.pixels[3 + i * 4] = 0;
    }
}

static HDC device_context, frame_device_context;
HFONT font, font2;
void text(char* t, float x, float y, int sc, HFONT f) {

    SelectObject(frame_device_context, f);
    SetTextColor(frame_device_context, RGB(0, 255*(!(s.t.c.g>100)), 0));
    SetBkMode(frame_device_context, 2);
    SetBkColor(frame_device_context, RGB(s.t.c.r, s.t.c.g, s.t.c.b));
    RECT r = { x, frame.height - y, x + sc, frame.height - y + sc };
    DrawTextA(frame_device_context, t, -1, &r, 0);
}

void sample(struct frame src, struct frame dst, int ox, int oy) {
    for (int y = 0; y < dst.height; y++) {
        int sy = y + oy;
        if (sy < 0 || sy >= src.height) continue;
        for (int x = 0; x < dst.width; x++) {
            int sx = x + ox;
            if (sx < 0 || sx >= src.width) continue;

            int si = (sx + sy * src.width) * 4;
            int di = (x + y * dst.width) * 4;

            unsigned char a = src.pixels[si + 3];
            if (a == 0) continue;                            // nothing drawn

            if (a == 255) {                                  // opaque: direct copy
                dst.pixels[di + 0] = src.pixels[si + 0];     // B
                dst.pixels[di + 1] = src.pixels[si + 1];     // G
                dst.pixels[di + 2] = src.pixels[si + 2];     // R
            }
            else {                                         // partial: blend
                dst.pixels[di + 0] = (src.pixels[si + 0] * a +
                    dst.pixels[di + 0] * (255 - a)) / 255;
                dst.pixels[di + 1] = (src.pixels[si + 1] * a +
                    dst.pixels[di + 1] * (255 - a)) / 255;
                dst.pixels[di + 2] = (src.pixels[si + 2] * a +
                    dst.pixels[di + 2] * (255 - a)) / 255;
            }
        }
    }
}

void paint(struct frame f) {
    clear(f);
    sample(f2, f, (int)-s.dx, (int)-s.dy);
    ring(f, (struct v2) { s.t.x, s.t.y }, red, 3);
    ring(f, (struct v2) { s.scene[s.control].x, s.scene[s.control].y }, cyan, 11);
    for (int i = 0; i < count; i++) {
        if (!s.scene[i].is_spawned) continue;
        if (!strcmp(s.scene[i].name, "note")) {
            point(f, s.scene[i].x*16, -(s.scene[i].y/4)-(s.scene[i].channel*32), s.scene[i].c);
            continue; }
        if (!strcmp(s.scene[i].name, "nstop")) {
            point(f, s.scene[i].x * 16, -(s.scene[i].y/4)-(s.scene[i].channel*32), red);
            continue;
        }
        if (!strcmp(s.scene[i].name, "nstop")) continue;
        ring(f, (struct v2) { s.scene[i].x, s.scene[i].y }, s.scene[i].c, s.scene[i].s);
        if (!strcmp(s.scene[i].name, "tower"))
            circle(f, (struct v2) { s.scene[i].x, s.scene[i].y }, s.scene[i].c, s.scene[i].s);
        if (!strcmp(s.scene[i].name, "point"))
            circle(f, (struct v2) { s.scene[i].x, s.scene[i].y }, s.scene[i].c, s.scene[i].s);
        if (!strcmp(s.scene[i].name, "char"))
            ring(f,
                rot_or((struct v2) { s.scene[i].x, s.scene[i].y + 4 }, (struct v2) { s.scene[i].x, s.scene[i].y },
                    s.scene[i].r
                ),
                red, s.scene[i].s - 2);
    }
    if (!strcmp("select", tools[s.t.id])) {
        text("a", s.t.ra.x + s.dx, s.t.ra.y + s.dy, 16, font);
        text("b", s.t.rb.x + s.dx, s.t.rb.y + s.dy, 16, font);
    }
    if (GetAsyncKeyState('V') & 0x8000) {
    for (int i = 0; i < count; i++) {
        if (!s.scene[i].is_spawned) continue;
            text(s.scene[i].name, s.scene[i].x+s.dx + 8, s.scene[i].y+s.dy + 6, 32, font2);
        }
    }
    char str[128];
    sprintf(str, "Hi! %i/:%i \n%i/:%i \n f:%ik \n Score: %i/%i \n %.1f \nT:%s \n%.1f %.1f %.1f %.1f \n S:%s[%i] \n M:%s\n C:%i",
        count, s.spawned, sq, s.seq.c, s.frames / 1000, s.score, SCORE, s.time,
        tools[s.t.id], s.t.x, s.t.y, s.t.s, s.t.r, s.scene[s.select].name, s.select, mat[s.t.mat_id], s.channel
    );
    text(str, 0, frame.height, 128, font);
    text(s.msg, 0, 32, frame.width, font);
}
static BITMAPINFO frame_bitmap_info;
static HBITMAP frame_bitmap;
static PAINTSTRUCT ps;
static WNDCLASS window_class;
static HWND window_handle;
MSG msg;
char isTracking = 0;

static int  is_fullscreen = 0;
static WINDOWPLACEMENT wp_prev = { sizeof(WINDOWPLACEMENT) };
static LONG_PTR style_prev = 0;
void toggle_fullscreen(HWND hwnd) {
    if (!is_fullscreen) {
        style_prev = GetWindowLongPtr(hwnd, GWL_STYLE);
        wp_prev.length = sizeof(WINDOWPLACEMENT);
        GetWindowPlacement(hwnd, &wp_prev);
        MONITORINFO mi = { sizeof(mi) };
        GetMonitorInfo(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi);
        SetWindowLongPtr(hwnd, GWL_STYLE,
            style_prev & ~(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX |
                WS_MAXIMIZEBOX | WS_SYSMENU));
        SetWindowPos(hwnd, HWND_TOP,
            mi.rcMonitor.left, mi.rcMonitor.top,
            mi.rcMonitor.right - mi.rcMonitor.left,
            mi.rcMonitor.bottom - mi.rcMonitor.top,
            SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        is_fullscreen = 1;
    }
    else {
        SetWindowLongPtr(hwnd, GWL_STYLE, style_prev);
        SetWindowPlacement(hwnd, &wp_prev);
        SetWindowPos(hwnd, NULL, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
            SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        is_fullscreen = 0;
    }
    SetForegroundWindow(hwnd);
}

LRESULT CALLBACK wpm(HWND window_handle,
    UINT message, WPARAM wParam, LPARAM lParam) {

    int x = LOWORD(lParam);
    int y = frame.height - HIWORD(lParam);
    switch (message) {
    case WM_CHAR: {
        if (!s.is_text) break;
        char ch = (char)wParam;
        if (ch == '\b') {
            if (s.msg_len > 0) s.msg[--s.msg_len] = '\0';
        }
        else if (ch == '\r') {
            printf("player:%s\n", s.msg);
            s.msg_len = 0;
            s.msg[0] = '\0';
            s.is_text = 0;
        }
        else if (ch >= 32 && ch <= 126 && s.msg_len < sizeof(s.msg) - 1) {
            s.msg[s.msg_len++] = ch;
            s.msg[s.msg_len] = '\0';
        }
    } break;
    }

    if (message == WM_KEYDOWN) {
        if (wParam <= 57 && wParam >= 48) s.t.id = wParam - 49;
        if (wParam == VK_F11 && !(lParam & (1 << 30))) {
            toggle_fullscreen(window_handle);
        }
    }
    if (message == WM_SYSKEYDOWN && wParam == VK_RETURN) {
        s.is_text = 1;
    }
    if (message == WM_SYSKEYDOWN && wParam == VK_RETURN && !(lParam & (1 << 30))) {
        toggle_fullscreen(window_handle);
    }

    if (message == WM_KEYDOWN && wParam == 'R') reset(16, 16, 0);
    if (message == WM_KEYDOWN && wParam == 'P') {
        char path[MAX_PATH];
        GetModuleFileNameA(NULL, path, MAX_PATH);
        STARTUPINFOA si = { 0 };
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi = { 0 };
        CreateProcessA(
            path,       // Path to current executable
            "",   // Mutable command line buffer
            NULL,       // Process handle not inheritable
            NULL,       // Thread handle not inheritable
            FALSE,      // Set handle inheritance to FALSE
            0,          // No creation flags (use CREATE_NEW_CONSOLE for a separate console)
            NULL,       // Use parent's environment block
            NULL,       // Use parent's starting directory
            &si,
            &pi);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
    if (message == WM_KEYDOWN && wParam == 'T') s.seq=seq_empty;
    if (message == WM_KEYDOWN && wParam == 'L') load();
    if (message == WM_KEYDOWN && wParam == 'J') save();
    if (message == WM_KEYDOWN && wParam == 'Z') s.dx += 1000;
    if (message == WM_KEYDOWN && wParam == 'X') s.dx -= 1000;
    if (message == WM_KEYDOWN && wParam == 'H')
    {
        if (!is_sock) {
            WSAStartup(MAKEWORD(2, 2), &wsa);
            sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
            u_long nb = 1;
            ioctlsocket(sock, FIONBIO, &nb);
            addr.sin_family = AF_INET;
            addr.sin_addr.s_addr = htonl(INADDR_ANY);
            addr.sin_port = htons((u_short)atoi("12345"));
            if (bind(sock, (struct sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
                printf("bind failed: %d\n", WSAGetLastError());
            }
            is_sock = 1;

        }
    }
    if (message == WM_KEYDOWN && wParam == 'M') { s.t.id = 11; tool(); }
    if (message == WM_KEYDOWN && wParam == VK_SHIFT) s.speed = 1;
    if (message == WM_KEYUP && wParam == VK_SHIFT) s.speed = 0;
    if (message == WM_KEYDOWN && wParam == 'Y') {
        char c = s.channel; c++; c %= 3; channel(c);
    }
    if (message == WM_KEYDOWN && wParam == VK_ESCAPE) { s.quit = 1; }
    if (message == WM_KEYDOWN && wParam == VK_TAB) {

        if (!s.is_mouse) {
            while (ShowCursor(TRUE) <= 0);
            POINT p = { s.t.x + s.dx, frame.height - s.t.y - s.dy };
            ClientToScreen(window_handle, &p);
            SetCursorPos(p.x, p.y);
        }
        x -= s.dx;
        y -= s.dy;
        s.is_mouse = 1;
    }
    if (message == WM_KEYUP && wParam == VK_TAB) {
        while (ShowCursor(FALSE) >= 0);
        if (isTracking) {
            s.is_mouse = 0;
            RECT rc;
            GetClientRect(window_handle, &rc);
            POINT center = { rc.right / 2, rc.bottom / 2 };
            ClientToScreen(window_handle, &center);
            SetCursorPos(center.x, center.y);
            s.t.counter = 0; s.t.id = 10; tool(); s.t.id = 2;
        }
    }

    switch (message) {
    case WM_QUIT: {} break;
    case WM_DESTROY: {
        s.quit = 1;
    } break;
    case WM_MOUSEMOVE: {
        if (!isTracking) {
            TRACKMOUSEEVENT tme = { 0 };
            tme.cbSize = sizeof(TRACKMOUSEEVENT);
            tme.dwFlags = TME_LEAVE;
            tme.hwndTrack = window_handle;
            if (TrackMouseEvent(&tme)) { isTracking = 1; }
        }
        if (s.is_mouse) {
            x -= s.dx;
            y -= s.dy;
            s.look_x = x;
            s.look_y = y;
            s.t.x = x;
            s.t.y = y;
            printf("M %i %i \n", x, y);

            for (int i = 0; i < count; i++) {
                if (!s.scene[i].is_spawned) continue;
                if (dist(
                    (struct v2){x,y},
                    (struct v2){s.scene[i].x,s.scene[i].y}
                )< s.scene[i].s)
                    s.select = i;
            }
        }
        if (!s.is_mouse) {
            s.mx = x;
            s.my = y;
            RECT rc; int dx, dy;
            GetClientRect(window_handle, &rc);
            POINT c = { rc.right / 2, rc.bottom / 2 };
            dx = x - c.x;
            dy = y - c.y;
            if (s.my != c.y || s.mx != c.x) {
                ClientToScreen(window_handle, &c);
                char b[16];
                sprintf(b, "L|%i|%i\n", dx, dy);
                if (is_sock) {
                    sendto(sock, b, 1233, 0, (struct sockaddr*)&local_dest, sizeof(local_dest));
                }
                s.scene[s.control].r -= dx / 333.;
                SetCursorPos(c.x, c.y);
                if (!(rand() % 333)) {
                    midiOutShortMsg(hMidiOut, 0x00000090 | (90 + rand() % 3 << 8) | (rand() % 11 << 16));
                    midiOutShortMsg(m2, 0x00000090 | (90 + rand() % 3 << 8) | (rand() % 22 << 16));
                }
            }

        }
        if (!(GetAsyncKeyState('F') & 0x8000)) break;
        reset(x, y, 0);
    } break;
    case WM_MOUSELEAVE: {
        isTracking = 0;
    } break;
    case WM_LBUTTONDOWN: {
        if (!s.is_mouse) break;
        x -= s.dx;
        y -= s.dy;
        if (!strcmp("select", tools[s.t.id])) {
            s.t.id = 8;
            tool();
        }
        if (!strcmp("sample", tools[s.t.id])) {
            tool();
        }
        if (!strcmp("spawn", tools[s.t.id])) { s.t.id = 0; tool(); s.t.id = 7; tool(); }
        if (!strcmp("path", tools[s.t.id])) { tool(); }
        if (!strcmp("circle", tools[s.t.id])) { tool();    }
    } break;
    case WM_LBUTTONUP: {
        if (!s.is_mouse) break;
        x -= s.dx;
        y -= s.dy;
        if (!strcmp("sa", tools[s.t.id])) {
            s.t.id = 9;
            tool();
            s.t.id = 0;
        }

    } break;

    case WM_RBUTTONDOWN: {
        if (!s.is_mouse) break;
        x -= s.dx;
        y -= s.dy;
        s.fov /= 4.;
        printf("PT %i %i \n", x, y);
        int id = spawn((struct node) { "point", .x = x, .y = y, .s = 3, .c = blue });
        spawn((struct node) { "path", .x = x, .y = y, .s = 3, .c = blue });
        s.scene[s.control].is_path = 1;
        s.scene[s.control].path = id;
        s.scene[s.control].r = rot2((struct v2) { s.scene[s.control].x, s.scene[s.control].y },
            (struct v2) {
            s.scene[id].x, s.scene[id].y
        }
        );
        char p = s.t.id;
        s.t.id = 6;
        tool();
        s.t.id = p;
    } break;
    case WM_RBUTTONUP: { s.fov *= 4.; } break;
    case WM_PAINT: {
        device_context = BeginPaint(window_handle, &ps);
        paint(frame);
        StretchBlt(
            device_context, ps.rcPaint.left, ps.rcPaint.top,
            frame.width,
            frame.height,
            frame_device_context, ps.rcPaint.left, ps.rcPaint.top, frame.width, frame.height,
            SRCCOPY
        );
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

void CALLBACK MidiInProc(HMIDIIN hMidiIn, UINT wMsg, DWORD_PTR dwInstance, DWORD_PTR dwParam1, DWORD_PTR dwParam2) {
    if (wMsg == MIM_DATA) {
        BYTE status = (BYTE)(dwParam1 & 0xFF);
        BYTE data1 = (BYTE)((dwParam1 >> 8) & 0xFF);
        BYTE data2 = (BYTE)((dwParam1 >> 16) & 0xFF);
        printf("A: %d, B: %d\n", data1, data2);
        char ch = 0;
        ch = s.t.x / 12;
        if ((status & 0xF0) == 0x90 && data2 > 0) {
           // note(ch, data1, data2);
            s.select = get_name(0,"note");
            s.t.id = 0; tool(); 
            s.t.x = s.time;
            s.t.y = data1;
            s.t.s = data2;
            s.t.ch = s.channel;
            s.t.id = 7; tool();
        }
        else if ((status & 0xF0) == 0x80 || ((status & 0xF0) == 0x90 && data2 == 0)) {
            s.select = get_name(0, "nstop");
            s.t.id = 0; tool();
            s.t.x = s.time;
            s.t.y = data1;
            s.t.s = 0;
            s.t.ch = s.channel;
            s.t.id = 7; tool();
           // note(ch, data1, 0);
        }
    }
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
    window_class.hbrBackground = CreateSolidBrush(RGB(0, 255, 0));
    RegisterClassA(&window_class);

    frame_bitmap_info.bmiHeader.biSize = sizeof(frame_bitmap_info.bmiHeader);
    frame_bitmap_info.bmiHeader.biPlanes = 1;
    frame_bitmap_info.bmiHeader.biBitCount = 32;
    frame_bitmap_info.bmiHeader.biCompression = BI_RGB;
    frame_device_context = CreateCompatibleDC(0);
    window_handle = CreateWindowA("My Window Class", L"snry template", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        24, 77, 789, 345, NULL, NULL, hInstance, NULL);
    if (window_handle == NULL) { return -1; }

    font = CreateFontA(15, 0, 0, 0, FW_NORMAL, 0, 0, 0,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
        DEFAULT_PITCH, "Small Fonts");
    font2 = CreateFontA(
       12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        ANSI_CHARSET, OUT_RASTER_PRECIS, CLIP_DEFAULT_PRECIS,
        NONANTIALIASED_QUALITY, FIXED_PITCH | FF_DONTCARE,
        "Small Fonts"
    );
    COLORREF titleBackgroundColor = RGB(45, 45, 45, 35);
    DwmSetWindowAttribute(window_handle, DWMWA_CAPTION_COLOR,
        &titleBackgroundColor, sizeof(titleBackgroundColor));

    console();
    if (midiInOpen(&hMidiIn, 0, (DWORD_PTR)MidiInProc, 0, CALLBACK_FUNCTION) != MMSYSERR_NOERROR) {
        printf("Error opening MIDI input.\n");
        midiOutClose(hMidiOut);
    }
    if (midiOutOpen(&hMidiOut, 0, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {}
    if (midiOutOpen(&m2, 1, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {}
    midiInStart(hMidiIn);

    consoleWindow = GetConsoleWindow();
    SetWindowPos(consoleWindow, 0, 33, 432, 512, 256, 0);
    SetForegroundWindow(window_handle);

    ShowCursor(FALSE);
    SetConsoleOutputCP(CP_UTF8);

    QueryPerformanceCounter(&s.start);
    local_dest.sin_family = AF_INET;
    local_dest.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    local_dest.sin_port = htons(12345);

    RECT rc;
    GetClientRect(window_handle, &rc);
    POINT center = { rc.right / 2, rc.bottom / 2 };
    ClientToScreen(window_handle, &center);
    SetCursorPos(center.x, center.y);

    paint(frame);
    load();
    paint(frame);
    reset(1, 1, 0);
    paint(frame);
    reset(1, 1, 0);

    while (!s.quit) {

        QueryPerformanceFrequency(&s.freq);
        QueryPerformanceCounter(&s.end);
        if (GetForegroundWindow() == window_handle) {
            if (isTracking) {
                if (GetAsyncKeyState(VK_LBUTTON) & 0x8000) {
                    if (!strcmp("pixel", tools[s.t.id])) {
                        tool();
                    }
                    if (!strcmp("path", tools[s.t.id])) {
                        tool();
                    }
                }
            }

            if (GetAsyncKeyState('W') & 0x8000) {
                struct v2 f = forward(s.scene[s.control].r);
                if (!(rand() % 333)) {
                    midiOutShortMsg(hMidiOut, 0x00000090 | (100 + rand() % 22 << 8) | (rand() % 16 << 16));
                    midiOutShortMsg(m2, 0x00000090 | (100 + rand() % 22 << 8) | (rand() % 32 << 16));
                }
                s.scene[s.control].y += f.y / 11.;
                s.scene[s.control].x += f.x / 11.;
            }
            if (GetAsyncKeyState('D') & 0x8000) {
                struct v2 f = right(s.scene[s.control].r);
                s.scene[s.control].y += f.y / 44.;
                s.scene[s.control].x += f.x / 44.;
            }
            if (GetAsyncKeyState('S') & 0x8000) {
                struct v2 f = forward(s.scene[s.control].r);
                s.scene[s.control].y -= f.y / 33.;
                s.scene[s.control].x -= f.x / 33.;
            }
            if (GetAsyncKeyState('A') & 0x8000) {
                struct v2 f = right(s.scene[s.control].r);
                s.scene[s.control].y -= f.y / 44.;
                s.scene[s.control].x -= f.x / 44.;
            }
            if (GetAsyncKeyState('Q') & 0x8000) { int n = get_name(s.control, "char"); s.control = n; }
            if (GetAsyncKeyState(VK_UP) & 0x8000) { s.dy -= 1.; }
            if (GetAsyncKeyState(VK_DOWN) & 0x8000) { s.dy += 1.; }
            if (GetAsyncKeyState(VK_RIGHT) & 0x8000) { s.dx -= 1.; }
            if (GetAsyncKeyState(VK_LEFT) & 0x8000) { s.dx += 1.; }
        }
        process(.1);
        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        // Sleep(1);
        InvalidateRect(window_handle, NULL, FALSE);
        UpdateWindow(window_handle);

    }
    midiOutReset(m2);
    midiOutReset(hMidiOut);
    return 0;
}
