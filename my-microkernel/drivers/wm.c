#include <stdint.h>
#include <stddef.h>

/* --- Единый протокол IPC --- */
typedef struct {
    int sender_id;
    uint64_t cmd;
    uint64_t arg1;
    uint64_t arg2;
    uint64_t arg3;
} message_t;

static inline void sys_ipc_recv(message_t *m) {
    asm volatile (
        "int $0x80"
        :
        : "a"(1ULL), "D"(m)
        : "rcx", "r11", "memory"
    );
}

static inline void sys_ipc_send(int dest, const message_t *m) {
    asm volatile (
        "int $0x80"
        :
        : "a"(2ULL), "D"((uint64_t)(int64_t)dest), "S"(m)
        : "rcx", "r11", "memory"
    );
}

/* --- Встроенный растровый шрифт 8x8 --- */
static const uint8_t font[128][8] = {
    [' '] = {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    ['>'] = {0x30,0x18,0x0C,0x06,0x0C,0x18,0x30,0x00},
    ['<'] = {0x0C,0x18,0x30,0x60,0x30,0x18,0x0C,0x00},
    ['.'] = {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00},
    [','] = {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x30},
    [':'] = {0x00,0x18,0x18,0x00,0x18,0x18,0x00,0x00},
    ['-'] = {0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00},
    ['!'] = {0x18,0x18,0x18,0x18,0x18,0x00,0x18,0x00},
    ['/'] = {0x06,0x0C,0x18,0x30,0x60,0x40,0x00,0x00},
    ['|'] = {0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x00},
    ['('] = {0x0C,0x18,0x30,0x30,0x30,0x18,0x0C,0x00},
    [')'] = {0x30,0x18,0x0C,0x0C,0x0C,0x18,0x30,0x00},
    ['A'] = {0x18,0x3C,0x66,0x66,0x7E,0x66,0x66,0x00},
    ['B'] = {0x7C,0x66,0x66,0x7C,0x66,0x66,0x7C,0x00},
    ['C'] = {0x3C,0x66,0x60,0x60,0x60,0x66,0x3C,0x00},
    ['D'] = {0x78,0x6C,0x66,0x66,0x66,0x6C,0x78,0x00},
    ['E'] = {0x7E,0x60,0x60,0x7C,0x60,0x60,0x7E,0x00},
    ['F'] = {0x7E,0x60,0x60,0x7C,0x60,0x60,0x60,0x00},
    ['G'] = {0x3C,0x66,0x60,0x6E,0x66,0x66,0x3C,0x00},
    ['H'] = {0x66,0x66,0x66,0x7E,0x66,0x66,0x66,0x00},
    ['I'] = {0x3C,0x18,0x18,0x18,0x18,0x18,0x3C,0x00},
    ['J'] = {0x1E,0x0C,0x0C,0x0C,0x6C,0x6C,0x38,0x00},
    ['K'] = {0x66,0x6C,0x78,0x70,0x78,0x6C,0x66,0x00},
    ['L'] = {0x60,0x60,0x60,0x60,0x60,0x60,0x7E,0x00},
    ['M'] = {0x63,0x77,0x7F,0x6B,0x63,0x63,0x63,0x00},
    ['N'] = {0x66,0x76,0x7E,0x7E,0x6E,0x66,0x66,0x00},
    ['O'] = {0x3C,0x66,0x66,0x66,0x66,0x66,0x3C,0x00},
    ['P'] = {0x7C,0x66,0x66,0x7C,0x60,0x60,0x60,0x00},
    ['Q'] = {0x3C,0x66,0x66,0x66,0x6E,0x3C,0x06,0x00},
    ['R'] = {0x7C,0x66,0x66,0x7C,0x6C,0x66,0x66,0x00},
    ['S'] = {0x3C,0x66,0x60,0x3C,0x06,0x66,0x3C,0x00},
    ['T'] = {0x7E,0x18,0x18,0x18,0x18,0x18,0x18,0x00},
    ['U'] = {0x66,0x66,0x66,0x66,0x66,0x66,0x3C,0x00},
    ['V'] = {0x66,0x66,0x66,0x66,0x66,0x3C,0x18,0x00},
    ['W'] = {0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0x00},
    ['X'] = {0x66,0x66,0x3C,0x18,0x3C,0x66,0x66,0x00},
    ['Y'] = {0x66,0x66,0x66,0x3C,0x18,0x18,0x18,0x00},
    ['Z'] = {0x7E,0x0C,0x18,0x30,0x60,0x60,0x7E,0x00},
    ['0'] = {0x3C,0x66,0x6E,0x76,0x66,0x66,0x3C,0x00},
    ['1'] = {0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0x00},
    ['2'] = {0x3C,0x66,0x06,0x1C,0x30,0x60,0x7E,0x00},
    ['3'] = {0x3C,0x66,0x06,0x1C,0x06,0x66,0x3C,0x00},
    ['4'] = {0x0C,0x1C,0x3C,0x6C,0x7E,0x0C,0x0C,0x00},
    ['5'] = {0x7E,0x60,0x7C,0x06,0x06,0x66,0x3C,0x00},
    ['6'] = {0x3C,0x60,0x7C,0x66,0x66,0x66,0x3C,0x00},
    ['7'] = {0x7E,0x66,0x0C,0x18,0x18,0x18,0x18,0x00},
    ['8'] = {0x3C,0x66,0x66,0x3C,0x66,0x66,0x3C,0x00},
    ['9'] = {0x3C,0x66,0x66,0x3E,0x06,0x66,0x3C,0x00},
};

/* --- Спрайт курсора мыши (12x16 пикселей) --- */
static const uint16_t cursor_bmp[16] = {
    0x8000, 0xC000, 0xE000, 0xF000, 0xF800, 0xFC00, 0xFE00, 0xFF00,
    0xFF80, 0xFFC0, 0xFE00, 0xEF00, 0xCF00, 0x8780, 0x0780, 0x0300
};

#define MAX_W 1024
#define MAX_H 768
#define WIN_ROWS 24
#define WIN_COLS 48

static uint8_t *fb_hw = 0;
static uint32_t backbuf[MAX_W * MAX_H];
static uint64_t pitch = 0;
static int width = MAX_W;
static int height = MAX_H;

typedef struct {
    int x, y, w, h;
    const char *title;
    char text[WIN_ROWS][WIN_COLS];
    int cx, cy;
} window_t;

static window_t wins[2] = {
    { .x = 30,  .y = 45, .w = 480, .h = 420, .title = "TERMINAL (SHELL.ELF)",   .cx = 0, .cy = 0 },
    { .x = 530, .y = 45, .w = 450, .h = 420, .title = "FILE MANAGER (VFS.SRV)", .cx = 0, .cy = 0 }
};

static int active_win = 0;
static int dragging_win = -1;
static int drag_offset_x = 0, drag_offset_y = 0;
static int prev_btn = 0;
static int cur_x = 400, cur_y = 300;

static void clear_row(window_t *w, int r) {
    if (r < 0 || r >= WIN_ROWS) return;
    for (int k = 0; k < WIN_COLS; k++) {
        w->text[r][k] = '\0';
    }
}

static void clear_window(window_t *w) {
    for (int r = 0; r < WIN_ROWS; r++) {
        clear_row(w, r);
    }
    w->cx = 0;
    w->cy = 0;
}

static void fill_rect(int x, int y, int w, int h, uint32_t col) {
    for (int dy = 0; dy < h; dy++) {
        int py = y + dy;
        if (py < 0 || py >= height) continue;
        for (int dx = 0; dx < w; dx++) {
            int px = x + dx;
            if (px >= 0 && px < width) {
                backbuf[py * MAX_W + px] = col;
            }
        }
    }
}

static void draw_char_buf(int px, int py, char c, uint32_t col) {
    uint8_t idx = (uint8_t)c;
    if (idx >= 128) idx = ' ';
    const uint8_t *g = font[idx];
    for (int y = 0; y < 8; y++) {
        for (int x = 0; x < 8; x++) {
            if (g[y] & (1U << (7 - x))) {
                int sx = px + x;
                int sy = py + y;
                if (sx >= 0 && sx < width && sy >= 0 && sy < height) {
                    backbuf[sy * MAX_W + sx] = col;
                }
            }
        }
    }
}

static void draw_str_buf(int px, int py, const char *s, uint32_t col) {
    if (!s) return;
    while (*s) {
        draw_char_buf(px, py, *s++, col);
        px += 9;
    }
}

static void scroll_up(window_t *w) {
    for (int r = 1; r < WIN_ROWS; r++) {
        for (int k = 0; k < WIN_COLS; k++) {
            w->text[r - 1][k] = w->text[r][k];
        }
    }
    clear_row(w, WIN_ROWS - 1);
    w->cy = WIN_ROWS - 1;
    w->cx = 0;
}

static void win_putc(int id, char c) {
    if (id < 0 || id > 1) return;
    window_t *w = &wins[id];

    if (c == '\n') {
        w->cx = 0;
        w->cy++;
        if (w->cy >= WIN_ROWS) {
            scroll_up(w);
        }
        return;
    }

    if (c == '\b') {
        if (w->cx > 0) {
            w->cx--;
            w->text[w->cy][w->cx] = '\0';
        }
        return;
    }

    if (c >= ' ' && c < 127) {
        if (w->cx >= WIN_COLS - 1) {
            w->cx = 0;
            w->cy++;
            if (w->cy >= WIN_ROWS) {
                scroll_up(w);
            }
        }
        w->text[w->cy][w->cx++] = c;
        w->text[w->cy][w->cx] = '\0';
    }
}

static int cursor_bit(int x, int y) {
    if (x < 0 || x >= 12 || y < 0 || y >= 16) return 0;
    return (cursor_bmp[y] & (0x8000U >> x)) != 0;
}

static void draw_cursor_buf(int x, int y) {
    for (int dy = -1; dy <= 16; dy++) {
        for (int dx = -1; dx <= 12; dx++) {
            int sx = x + dx;
            int sy = y + dy;
            if (sx < 0 || sx >= width || sy < 0 || sy >= height) continue;

            if (cursor_bit(dx, dy)) {
                backbuf[sy * MAX_W + sx] = 0x00FFFFFF;
            } else if (cursor_bit(dx - 1, dy) || cursor_bit(dx + 1, dy) ||
                       cursor_bit(dx, dy - 1) || cursor_bit(dx, dy + 1)) {
                backbuf[sy * MAX_W + sx] = 0x000F172A;
            }
        }
    }
}

static void render_all(void) {
    // 1. Рабочий стол и верхняя панель задач
    fill_rect(0, 0, width, height, 0x001E293B);
    fill_rect(0, 0, width, 26, 0x000F172A);
    draw_str_buf(12, 9, "MICROKERNEL OS GUI  |  DRAG TITLEBAR TO MOVE  |  CLICK TO FOCUS", 0x0094A3B8);

    // 2. Отрисовка окон (сначала фоновое, затем активное поверх)
    int order[2] = { 1 - active_win, active_win };
    for (int i = 0; i < 2; i++) {
        int id = order[i];
        window_t *w = &wins[id];
        uint32_t border = (id == active_win) ? 0x003B82F6 : 0x00475569;

        fill_rect(w->x - 2, w->y - 2, w->w + 4, w->h + 4, border);
        fill_rect(w->x, w->y, w->w, 24, border);
        fill_rect(w->x, w->y + 24, w->w, w->h - 24, 0x000B0F19);
        draw_str_buf(w->x + 8, w->y + 8, w->title, 0x00FFFFFF);

        for (int r = 0; r <= w->cy && r < WIN_ROWS; r++) {
            draw_str_buf(w->x + 10, w->y + 34 + r * 14, w->text[r], 0x00E2E8F0);
        }
    }

    // 3. Курсор мыши с контуром
    draw_cursor_buf(cur_x, cur_y);

    // 4. Копирование двойного буфера в framebuffer
    if (fb_hw && pitch >= (uint64_t)width * 4ULL) {
        for (int y = 0; y < height; y++) {
            uint32_t *dst_row = (uint32_t *)(fb_hw + (uint64_t)y * pitch);
            const uint32_t *src_row = &backbuf[y * MAX_W];
            for (int x = 0; x < width; x++) {
                dst_row[x] = src_row[x];
            }
        }
    }
}

void _start(void) {
    clear_window(&wins[0]);
    clear_window(&wins[1]);

    message_t msg;
    for (;;) {
        sys_ipc_recv(&msg);

        if (msg.cmd == 1) {
            fb_hw = (uint8_t *)msg.arg1;
            pitch = msg.arg2;
            int w = (int)(msg.arg3 & 0xFFFFFFFFULL);
            int h = (int)((msg.arg3 >> 32) & 0xFFFFFFFFULL);
            width = (w > MAX_W) ? MAX_W : (w > 0 ? w : MAX_W);
            height = (h > MAX_H) ? MAX_H : (h > 0 ? h : MAX_H);
            render_all();
        }
        else if (msg.cmd == 2) {
            win_putc((int)msg.arg2, (char)msg.arg1);
            render_all();
        }
        else if (msg.cmd == 3) {
            int id = (int)msg.arg1;
            if (id >= 0 && id <= 1) {
                clear_window(&wins[id]);
                render_all();
            }
        }
        else if (msg.cmd == 5) {
            cur_x = (int)msg.arg1;
            cur_y = (int)msg.arg2;
            int btn = (int)msg.arg3;

            if (cur_x < 0) cur_x = 0;
            if (cur_y < 0) cur_y = 0;
            if (cur_x >= width) cur_x = width - 1;
            if (cur_y >= height) cur_y = height - 1;

            if (btn == 1 && prev_btn == 0) {
                int order[2] = { active_win, 1 - active_win };
                for (int i = 0; i < 2; i++) {
                    int id = order[i];
                    if (cur_x >= wins[id].x && cur_x <= wins[id].x + wins[id].w &&
                        cur_y >= wins[id].y && cur_y <= wins[id].y + wins[id].h) {
                        active_win = id;
                        if (cur_y <= wins[id].y + 24) {
                            dragging_win = id;
                            drag_offset_x = cur_x - wins[id].x;
                            drag_offset_y = cur_y - wins[id].y;
                        }
                        break;
                    }
                }
            } else if (btn == 1 && dragging_win != -1) {
                wins[dragging_win].x = cur_x - drag_offset_x;
                wins[dragging_win].y = cur_y - drag_offset_y;
                if (wins[dragging_win].y < 28) wins[dragging_win].y = 28;
            } else if (btn == 0) {
                dragging_win = -1;
            }

            prev_btn = btn;
            render_all();
        }
    }
}