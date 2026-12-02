#include <stdint.h>

/* --- Структура IPC-сообщения (единая для ядра и всех модулей) --- */
typedef struct {
    int sender_id;
    uint64_t cmd;
    uint64_t arg1;
    uint64_t arg2;
    uint64_t arg3;
} message_t;

/* --- Системные вызовы микроядра (через прерывание int 0x80) --- */
static inline void sys_ipc_recv(message_t *msg) {
    asm volatile (
        "int $0x80"
        :
        : "a"(1ULL), "D"(msg)
        : "rcx", "r11", "memory"
    );
}

static inline void sys_ipc_send(int dest, const message_t *msg) {
    asm volatile (
        "int $0x80"
        :
        : "a"(2ULL), "D"((uint64_t)(int64_t)dest), "S"(msg)
        : "rcx", "r11", "memory"
    );
}

/* --- Таблица скан-кодов PS/2 (Set 1) в ASCII (нижний регистр для shell) --- */
static const char scancode_map[128] = {
    0,    27,   '1',  '2',  '3',  '4',  '5',  '6',  '7',  '8',  '9',  '0',  '-',  '=',  '\b',
    '\t', 'q',  'w',  'e',  'r',  't',  'y',  'u',  'i',  'o',  'p',  '[',  ']',  '\n',
    0,    'a',  's',  'd',  'f',  'g',  'h',  'j',  'k',  'l',  ';',  '\'', '`',  0,
    '\\', 'z',  'x',  'c',  'v',  'b',  'n',  'm',  ',',  '.',  '/',  0,    '*',  0,    ' '
};

/* --- Точка входа драйвера keyboard.drv (Task 2) --- */
void _start(void) {
    message_t msg;
    int ext_prefix = 0; // Флаг расширенного префикса 0xE0

    for (;;) {
        sys_ipc_recv(&msg);

        if (msg.cmd != 10) {
            continue;
        }

        uint8_t scancode = (uint8_t)msg.arg1;

        // Префикс расширенных клавиш (стрелки, Home/End, Delete и т.д.)
        if (scancode == 0xE0) {
            ext_prefix = 1;
            continue;
        }

        // Игнорируем отпускание клавиши (бит 7 == 1)
        if (scancode & 0x80) {
            ext_prefix = 0;
            continue;
        }

        // Пока не обрабатываем расширенные 0xE0-коды как обычные ASCII-символы
        if (ext_prefix) {
            ext_prefix = 0;
            continue;
        }

        if (scancode < 128) {
            char ch = scancode_map[scancode];
            if (ch != 0) {
                message_t key_msg = {
                    .sender_id = 0,
                    .cmd  = 20,
                    .arg1 = (uint64_t)(uint8_t)ch,
                    .arg2 = 0,
                    .arg3 = 0
                };
                sys_ipc_send(4, &key_msg);
            }
        }
    }
}