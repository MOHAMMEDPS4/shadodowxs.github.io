// language: C, file: src/main.c, target: PS4 (OpenOrbis + SDL2)
// Shadow Library — PS4 fPKG app. Reads games.json from the phone server and
// installs the selected .pkg via GoldHEN Remote Package Installer (127.0.0.1:12800).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/time.h>
#include <SDL2/SDL.h>

#define MAX_GAMES 64
#define TITLE_LEN 160
#define PKG_LEN   220
#define COLS 3
#define ROWS 3
#define PER_PAGE (COLS * ROWS)

typedef struct {
    char title[TITLE_LEN];
    char pkg[PKG_LEN];
    char size[32];
} Game;

static Game g_games[MAX_GAMES];
static int  g_count = 0;
static char g_base[256] = "http://192.168.1.2:8080";
static char g_msg[256]  = "Starting...";
static int  g_sel = 0;
static int  g_page = 0;
static SDL_GameController *g_pad = NULL;

/* 5x7 font, column-major, bit0 = top row, chars 32..90 */
static const unsigned char font5x7[59][5] = {
    {0x00,0x00,0x00,0x00,0x00}, {0x00,0x00,0x5F,0x00,0x00},
    {0x00,0x07,0x00,0x07,0x00}, {0x14,0x7F,0x14,0x7F,0x14},
    {0x24,0x2A,0x7F,0x2A,0x12}, {0x23,0x13,0x08,0x64,0x62},
    {0x36,0x49,0x55,0x22,0x50}, {0x00,0x05,0x03,0x00,0x00},
    {0x00,0x1C,0x22,0x41,0x00}, {0x00,0x41,0x22,0x1C,0x00},
    {0x14,0x08,0x3E,0x08,0x14}, {0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00}, {0x08,0x08,0x08,0x08,0x08},
    {0x00,0x60,0x60,0x00,0x00}, {0x20,0x10,0x08,0x04,0x02},
    {0x3E,0x51,0x49,0x45,0x3E}, {0x00,0x42,0x7F,0x40,0x00},
    {0x42,0x61,0x51,0x49,0x46}, {0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10}, {0x27,0x45,0x45,0x45,0x39},
    {0x3C,0x4A,0x49,0x49,0x30}, {0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36}, {0x06,0x49,0x49,0x29,0x1E},
    {0x00,0x36,0x36,0x00,0x00}, {0x00,0x56,0x36,0x00,0x00},
    {0x08,0x14,0x22,0x41,0x00}, {0x14,0x14,0x14,0x14,0x14},
    {0x00,0x41,0x22,0x14,0x08}, {0x02,0x01,0x51,0x09,0x06},
    {0x32,0x49,0x79,0x41,0x3E}, {0x7E,0x11,0x11,0x11,0x7E},
    {0x7F,0x49,0x49,0x49,0x36}, {0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C}, {0x7F,0x49,0x49,0x49,0x41},
    {0x7F,0x09,0x09,0x09,0x01}, {0x3E,0x41,0x49,0x49,0x7A},
    {0x7F,0x08,0x08,0x08,0x7F}, {0x00,0x41,0x7F,0x41,0x00},
    {0x20,0x40,0x41,0x3F,0x01}, {0x7F,0x08,0x14,0x22,0x41},
    {0x7F,0x40,0x40,0x40,0x40}, {0x7F,0x02,0x0C,0x02,0x7F},
    {0x7F,0x04,0x08,0x10,0x7F}, {0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06}, {0x3E,0x41,0x51,0x21,0x5E},
    {0x7F,0x09,0x19,0x29,0x46}, {0x46,0x49,0x49,0x49,0x31},
    {0x01,0x01,0x7F,0x01,0x01}, {0x3F,0x40,0x40,0x40,0x3F},
    {0x1F,0x20,0x40,0x20,0x1F}, {0x3F,0x40,0x38,0x40,0x3F},
    {0x63,0x14,0x08,0x14,0x63}, {0x07,0x08,0x70,0x08,0x07},
    {0x61,0x51,0x49,0x45,0x43},
};

static void draw_text(SDL_Renderer *ren, int x, int y, int scale,
                      const char *s, SDL_Color col) {
    SDL_SetRenderDrawColor(ren, col.r, col.g, col.b, 255);
    int cx = x;
    for (const char *p = s; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c == ' ') { cx += 4 * scale; continue; }
        if (c < 32 || c > 90) { cx += 6 * scale; continue; }
        const unsigned char *g = font5x7[c - 32];
        for (int ci = 0; ci < 5; ci++)
            for (int row = 0; row < 7; row++)
                if (g[ci] & (1 << row)) {
                    SDL_Rect r = { cx + ci * scale, y + row * scale, scale, scale };
                    SDL_RenderFillRect(ren, &r);
                }
        cx += 6 * scale;
    }
}

static int tcp_connect(const char *ip, int port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons((unsigned short)port);
    sa.sin_addr.s_addr = inet_addr(ip);
    if (connect(fd, (struct sockaddr *)&sa, sizeof(sa)) != 0) {
        close(fd);
        return -1;
    }
    struct timeval tv = { 5, 0 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    return fd;
}

static int http_get(const char *ip, int port, const char *path,
                    char *out, int out_cap) {
    int fd = tcp_connect(ip, port);
    if (fd < 0) return -1;
    char req[512];
    snprintf(req, sizeof(req),
             "GET %s HTTP/1.0\r\nHost: %s:%d\r\nConnection: close\r\n\r\n",
             path, ip, port);
    if (send(fd, req, strlen(req), 0) < 0) { close(fd); return -1; }
    int total = 0;
    while (total < out_cap - 1) {
        int n = recv(fd, out + total, out_cap - 1 - total, 0);
        if (n <= 0) break;
        total += n;
    }
    close(fd);
    out[total] = 0;
    char *body = strstr(out, "\r\n\r\n");
    if (body) {
        body += 4;
        memmove(out, body, strlen(body) + 1);
    }
    return 0;
}

static int http_post(const char *ip, int port, const char *path,
                     const char *json, char *out, int out_cap) {
    int fd = tcp_connect(ip, port);
    if (fd < 0) return -1;
    char hdr[512];
    int jlen = (int)strlen(json);
    snprintf(hdr, sizeof(hdr),
             "POST %s HTTP/1.1\r\nHost: %s:%d\r\n"
             "Content-Type: application/json\r\nContent-Length: %d\r\n"
             "Connection: close\r\n\r\n", path, ip, port, jlen);
    send(fd, hdr, strlen(hdr), 0);
    send(fd, json, jlen, 0);
    int total = 0;
    while (total < out_cap - 1) {
        int n = recv(fd, out + total, out_cap - 1 - total, 0);
        if (n <= 0) break;
        total += n;
    }
    close(fd);
    out[total] = 0;
    return 0;
}

static void parse_base(const char *url, char *ip, int *port,
                       char *root, int root_cap) {
    const char *p = url;
    if (strncmp(p, "http://", 7) == 0) p += 7;
    const char *slash = strchr(p, '/');
    char host[128];
    if (slash) {
        int n = (int)(slash - p);
        if (n > 127) n = 127;
        memcpy(host, p, n);
        host[n] = 0;
        snprintf(root, root_cap, "%s", slash);
    } else {
        snprintf(host, sizeof(host), "%s", p);
        root[0] = 0;
    }
    *port = 8080;
    char *colon = strchr(host, ':');
    if (colon) {
        *colon = 0;
        *port = atoi(colon + 1);
    }
    snprintf(ip, 64, "%s", host);
}

static int scan_key(const char *start, const char *end, const char *key,
                    char *out, int out_cap) {
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *k = strstr(start, pat);
    if (!k || k >= end) return 0;
    k += strlen(pat);
    while (k < end && *k && *k != ':') k++;
    if (k >= end || !*k) return 0;
    k++;
    while (k < end && (*k == ' ' || *k == '\t' || *k == '\n' || *k == '\r')) k++;
    if (k >= end || *k != '"') return 0;
    k++;
    int i = 0;
    while (k < end && *k && *k != '"' && i < out_cap - 1) {
        if (*k == '\\' && k + 1 < end) k++;
        out[i++] = *k++;
    }
    out[i] = 0;
    return 1;
}

static void parse_games(const char *json) {
    const char *p = json;
    while (g_count < MAX_GAMES) {
        const char *obj = strstr(p, "{");
        if (!obj) break;
        const char *end = strstr(obj, "}");
        if (!end) break;
        char title[TITLE_LEN] = {0}, pkg[PKG_LEN] = {0}, size[32] = {0};
        if (scan_key(obj, end, "title", title, sizeof(title)) &&
            scan_key(obj, end, "pkg", pkg, sizeof(pkg))) {
            scan_key(obj, end, "size", size, sizeof(size));
            Game *g = &g_games[g_count++];
            snprintf(g->title, sizeof(g->title), "%s", title);
            snprintf(g->pkg, sizeof(g->pkg), "%s", pkg);
            snprintf(g->size, sizeof(g->size), "%s", size);
        }
        p = end + 1;
    }
}

static void load_config(void) {
    const char *paths[] = {
        "/data/ShadowLibrary/config.txt",
        "/mnt/usb0/ShadowLibrary/config.txt",
    };
    for (int i = 0; i < 2; i++) {
        FILE *f = fopen(paths[i], "r");
        if (!f) continue;
        char line[256];
        if (fgets(line, sizeof(line), f)) {
            size_t n = strlen(line);
            while (n && (line[n - 1] == '\n' || line[n - 1] == '\r' || line[n - 1] == ' '))
                line[--n] = 0;
            if (strncmp(line, "http://", 7) == 0)
                snprintf(g_base, sizeof(g_base), "%s", line);
        }
        fclose(f);
        return;
    }
}

static int load_games(void) {
    char ip[64], root[64];
    int port;
    parse_base(g_base, ip, &port, root, sizeof(root));
    char path[160];
    if (root[0] == 0)
        snprintf(path, sizeof(path), "/games.json");
    else if (root[strlen(root) - 1] == '/')
        snprintf(path, sizeof(path), "%sgames.json", root);
    else
        snprintf(path, sizeof(path), "%s/games.json", root);

    static char resp[65536];
    if (http_get(ip, port, path, resp, sizeof(resp)) < 0) {
        snprintf(g_msg, sizeof(g_msg), "Cannot reach %s", g_base);
        return -1;
    }
    if (!strstr(resp, "\"games\"")) {
        snprintf(g_msg, sizeof(g_msg), "games.json: bad response");
        return -1;
    }
    g_count = 0;
    parse_games(resp);
    snprintf(g_msg, sizeof(g_msg), "Loaded %d games from %s", g_count, g_base);
    return 0;
}

static void install_game(int idx) {
    if (idx < 0 || idx >= g_count) return;
    char url[400];
    if (strncmp(g_games[idx].pkg, "http", 4) == 0)
        snprintf(url, sizeof(url), "%s", g_games[idx].pkg);
    else if (g_base[strlen(g_base) - 1] == '/')
        snprintf(url, sizeof(url), "%s%s", g_base, g_games[idx].pkg);
    else
        snprintf(url, sizeof(url), "%s/%s", g_base, g_games[idx].pkg);

    char json[512];
    snprintf(json, sizeof(json),
             "{\"type\":\"direct\",\"packages\":[\"%s\"]}", url);
    char resp[1024];
    if (http_post("127.0.0.1", 12800, "/api/install", json,
                  resp, sizeof(resp)) < 0) {
        snprintf(g_msg, sizeof(g_msg),
                 "RPI 12800 unreachable - enable it in GoldHEN");
        return;
    }
    if (strstr(resp, "\"status\":\"ok\"") || strstr(resp, "task_id")) {
        snprintf(g_msg, sizeof(g_msg), "Installing: %s", g_games[idx].title);
    } else {
        const char *j = strchr(resp, '{');
        snprintf(g_msg, sizeof(g_msg), "RPI error: %.120s", j ? j : resp);
    }
}

static void on_button(int b) {
    int last_page = g_count > 0 ? (g_count - 1) / PER_PAGE : 0;
    switch (b) {
        case 11: if (g_sel >= COLS) g_sel -= COLS; break;
        case 12: if (g_sel + COLS < g_count) g_sel += COLS; break;
        case 13: if (g_sel > 0) g_sel -= 1; break;
        case 14: if (g_sel + 1 < g_count) g_sel += 1; break;
        case 0:  install_game(g_sel); break;
        case 9:  if (g_page > 0) g_page--; break;
        case 10: if (g_page < last_page) g_page++; break;
        case 3:  load_games(); break;
        default: break;
    }
    if (g_count > 0) g_page = g_sel / PER_PAGE;
}

static void render(SDL_Renderer *ren) {
    SDL_SetRenderDrawColor(ren, 7, 8, 11, 255);
    SDL_RenderClear(ren);

    SDL_Color gold  = { 216, 162, 74, 255 };
    SDL_Color white = { 230, 232, 238, 255 };
    SDL_Color dim   = { 122, 132, 148, 255 };

    draw_text(ren, 60, 26, 5, "SHADOW LIBRARY", gold);
    draw_text(ren, 60, 74, 2, g_base, dim);

    int tw = 580, th = 240, gap = 30, ox = 60, oy = 120;
    if (g_count == 0) {
        draw_text(ren, 60, 160, 3, "NO GAMES - CHECK CONFIG + PHONE SERVER", dim);
    }
    for (int i = 0; i < PER_PAGE; i++) {
        int gi = g_page * PER_PAGE + i;
        if (gi >= g_count) break;
        int c = i % COLS, r = i / COLS;
        SDL_Rect rc = { ox + c * (tw + gap), oy + r * (th + gap), tw, th };
        int sel = (gi == g_sel);

        SDL_SetRenderDrawColor(ren, sel ? 0x1c : 0x0f, sel ? 0x1a : 0x12,
                               sel ? 0x14 : 0x18, 255);
        SDL_RenderFillRect(ren, &rc);
        SDL_SetRenderDrawColor(ren, sel ? 216 : 31, sel ? 162 : 37,
                               sel ? 74 : 48, 255);
        SDL_RenderDrawRect(ren, &rc);
        if (sel) {
            SDL_Rect in = { rc.x + 1, rc.y + 1, rc.w - 2, rc.h - 2 };
            SDL_RenderDrawRect(ren, &in);
        }

        char l1[32], l2[32];
        snprintf(l1, sizeof(l1), "%.28s", g_games[gi].title);
        if (strlen(g_games[gi].title) > 28)
            snprintf(l2, sizeof(l2), "%.28s", g_games[gi].title + 28);
        else
            l2[0] = 0;

        draw_text(ren, rc.x + 22, rc.y + 26, 3, l1, sel ? gold : white);
        if (l2[0]) draw_text(ren, rc.x + 22, rc.y + 62, 3, l2, sel ? gold : white);
        if (g_games[gi].size[0])
            draw_text(ren, rc.x + 22, rc.y + th - 34, 2, g_games[gi].size, dim);
    }

    SDL_Rect sb = { 0, 1080 - 70, 1920, 70 };
    SDL_SetRenderDrawColor(ren, 15, 18, 24, 255);
    SDL_RenderFillRect(ren, &sb);
    SDL_SetRenderDrawColor(ren, 31, 37, 48, 255);
    SDL_RenderDrawLine(ren, 0, 1080 - 70, 1920, 1080 - 70);
    draw_text(ren, 30, 1080 - 48, 2, g_msg, dim);

    int last_page = g_count > 0 ? (g_count - 1) / PER_PAGE + 1 : 1;
    char pg[32];
    snprintf(pg, sizeof(pg), "PAGE %d/%d", g_page + 1, last_page);
    draw_text(ren, 1920 - 200, 1080 - 48, 2, pg, dim);
}

int main(int argc, char **argv) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK) != 0)
        return 1;

    SDL_Window *win = SDL_CreateWindow("Shadow Library",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        1920, 1080, SDL_WINDOW_FULLSCREEN);
    if (!win) { SDL_Quit(); return 1; }

    SDL_Renderer *ren = SDL_CreateRenderer(win, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) { SDL_DestroyWindow(win); SDL_Quit(); return 1; }

    SDL_GameControllerEventState(SDL_ENABLE);
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        if (SDL_IsGameController(i)) {
            g_pad = SDL_GameControllerOpen(i);
            if (g_pad) break;
        }
    }

    load_config();
    load_games();

    int running = 1;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = 0;
            else if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE)
                running = 0;
            else if (e.type == SDL_CONTROLLERBUTTONDOWN)
                on_button(e.cbutton.button);
            else if (e.type == SDL_CONTROLLERDEVICEADDED && !g_pad)
                g_pad = SDL_GameControllerOpen(e.cdevice.which);
        }
        render(ren);
        SDL_RenderPresent(ren);
        SDL_Delay(16);
    }

    if (g_pad) SDL_GameControllerClose(g_pad);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}