#include <stdint.h>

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

static int mouse_x = 400;
static int mouse_y = 300;
static uint8_t cycle = 0;
static uint8_t packet[3];

/* Точка входа драйвера мыши (Task 1) */
void _start(void) {
    message_t msg;

    for (;;) {
        sys_ipc_recv(&msg);

        if (msg.cmd != 11) {
            continue;
        }

        uint8_t data = (uint8_t)msg.arg1;

        // Бит 3 в первом байте пакета PS/2 всегда равен 1 (синхронизация)
        if (cycle == 0 && !(data & 0x08)) {
            continue;
        }

        packet[cycle++] = data;
        if (cycle < 3) {
            continue;
        }
        cycle = 0;

        // Отбрасываем пакеты при переполнении осей X/Y
        if (packet[0] & 0xC0) {
            continue;
        }

        int dx = (int)packet[1] - ((packet[0] & 0x10) ? 256 : 0);
        int dy = (int)packet[2] - ((packet[0] & 0x20) ? 256 : 0);
        int left_btn = (packet[0] & 0x01) ? 1 : 0;

        mouse_x += dx;
        mouse_y -= dy; // Инверсия оси Y для экранных координат

        // Ограничиваем курсор пределами экрана 1024x768 с учётом размера спрайта
        if (mouse_x < 0) mouse_x = 0;
        if (mouse_y < 0) mouse_y = 0;
        if (mouse_x > 1012) mouse_x = 1012;
        if (mouse_y > 752) mouse_y = 752;

        message_t m_ev = {
            .sender_id = 0,
            .cmd  = 5,
            .arg1 = (uint64_t)mouse_x,
            .arg2 = (uint64_t)mouse_y,
            .arg3 = (uint64_t)left_btn
        };
        sys_ipc_send(0, &m_ev); // Task 0 = wm.drv
    }
}