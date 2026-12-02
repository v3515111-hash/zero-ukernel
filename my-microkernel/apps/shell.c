#include <stdint.h>
#include <stddef.h>

/* --- Структура IPC-сообщения (единая для всех компонентов ОС) --- */
typedef struct {
    int sender_id;
    uint64_t cmd;
    uint64_t arg1;
    uint64_t arg2;
    uint64_t arg3;
} message_t;

/* --- Системные вызовы микроядра (int 0x80) --- */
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

/* --- Утилиты работы со строками и выводом в окна --- */
static void win_print(int win_id, const char *s) {
    if (!s) return;
    while (*s) {
        message_t m = {
            .sender_id = 0,
            .cmd  = 2,
            .arg1 = (uint64_t)(uint8_t)(*s++),
            .arg2 = (uint64_t)win_id,
            .arg3 = 0
        };
        sys_ipc_send(0, &m); // Task 0 = wm.drv
    }
}

static char to_upper_ascii(char c) {
    if (c >= 'a' && c <= 'z') {
        return (char)(c - ('a' - 'A'));
    }
    return c;
}

static void str_to_upper_inplace(char *s) {
    while (*s) {
        *s = to_upper_ascii(*s);
        s++;
    }
}

static int str_eq(const char *a, const char *b) {
    while (*a && *b) {
        if (*a++ != *b++) return 0;
    }
    return *a == *b;
}

static int starts_with(const char *str, const char *prefix) {
    while (*prefix) {
        if (*str++ != *prefix++) return 0;
    }
    return 1;
}

/* --- Обновление окна File Manager (Окно 1) через запросы к VFS (Task 3) --- */
static void refresh_file_manager(void) {
    message_t clr = { .sender_id = 0, .cmd = 3, .arg1 = 1, .arg2 = 0, .arg3 = 0 };
    sys_ipc_send(0, &clr);
    win_print(1, "FILES IN /:\n-----------\n");

    message_t req = { .sender_id = 0, .cmd = 30, .arg1 = 0, .arg2 = 0, .arg3 = 0 }; // CMD_LIST
    sys_ipc_send(3, &req);

    message_t rep;
    for (;;) {
        sys_ipc_recv(&rep);
        if (rep.cmd == 31) {
            win_print(1, "- ");
            win_print(1, rep.arg1 ? (const char *)rep.arg1 : "<UNNAMED>");
            win_print(1, "\n");
        } else if (rep.cmd == 32) {
            break; // Конец списка файлов
        } else if (rep.cmd == 39) { // Ошибка от VFS (если используется)
            win_print(1, "<VFS ERROR>\n");
            break;
        }
    }
}

/* --- Выполнение введенной пользователем команды --- */
static void execute_command(char *cmd) {
    str_to_upper_inplace(cmd);

    if (str_eq(cmd, "HELP")) {
        win_print(0, "COMMANDS:\n");
        win_print(0, "  LS         - UPDATE FILE LIST\n");
        win_print(0, "  CAT <FILE> - READ FILE\n");
        win_print(0, "  TOUCH <F>  - CREATE FILE\n");
        win_print(0, "  RM <FILE>  - DELETE FILE\n");
        win_print(0, "  INFO       - SYSTEM INFO\n");
        win_print(0, "  CLEAR      - CLEAR TERMINAL\n");
        win_print(0, "  REBOOT     - RESTART PC\n");
    }
    else if (str_eq(cmd, "INFO")) {
        win_print(0, "MICROKERNEL OS X86-64 V0.3\n");
        win_print(0, "ARCH: MICROKERNEL + USER SERVERS\n");
    }
    else if (str_eq(cmd, "LS")) {
        refresh_file_manager();
        win_print(0, "FILE MANAGER UPDATED.\n");
    }
    else if (starts_with(cmd, "CAT ")) {
        const char *filename = cmd + 4;
        if (filename[0] == '\0') {
            win_print(0, "USAGE: CAT <FILENAME>\n");
            return;
        }
        message_t req = {
            .sender_id = 0,
            .cmd  = 33, // CMD_READ
            .arg1 = (uint64_t)filename,
            .arg2 = 0,
            .arg3 = 0
        };
        sys_ipc_send(3, &req);

        message_t rep;
        sys_ipc_recv(&rep);
        if (rep.arg1 != 0) {
            win_print(0, (const char *)rep.arg1);
            win_print(0, "\n");
        } else {
            win_print(0, "FILE NOT FOUND OR EMPTY.\n");
        }
    }
    else if (starts_with(cmd, "TOUCH ")) {
        const char *filename = cmd + 6;
        if (filename[0] == '\0') {
            win_print(0, "USAGE: TOUCH <FILENAME>\n");
            return;
        }
        message_t req = {
            .sender_id = 0,
            .cmd  = 35, // CMD_CREATE
            .arg1 = (uint64_t)filename,
            .arg2 = (uint64_t)"NEW FILE CREATED IN SHELL",
            .arg3 = 0
        };
        sys_ipc_send(3, &req);

        message_t rep;
        sys_ipc_recv(&rep);
        refresh_file_manager();
        win_print(0, rep.arg1 == 0 ? "FILE CREATED.\n" : "CREATE FAILED.\n");
    }
    else if (starts_with(cmd, "RM ")) {
        const char *filename = cmd + 3;
        if (filename[0] == '\0') {
            win_print(0, "USAGE: RM <FILENAME>\n");
            return;
        }
        message_t req = {
            .sender_id = 0,
            .cmd  = 37, // CMD_DELETE
            .arg1 = (uint64_t)filename,
            .arg2 = 0,
            .arg3 = 0
        };
        sys_ipc_send(3, &req);

        message_t rep;
        sys_ipc_recv(&rep);
        refresh_file_manager();
        win_print(0, rep.arg1 == 0 ? "FILE DELETED.\n" : "DELETE FAILED.\n");
    }
    else if (str_eq(cmd, "CLEAR")) {
        message_t clr = { .sender_id = 0, .cmd = 3, .arg1 = 0, .arg2 = 0, .arg3 = 0 };
        sys_ipc_send(0, &clr);
    }
    else if (str_eq(cmd, "REBOOT")) {
        win_print(0, "REBOOTING...\n");
        asm volatile ("outb %0, %1" :: "a"((uint8_t)0xFE), "Nd"((uint16_t)0x64));
        for (;;) asm volatile ("hlt");
    }
    else if (cmd[0] != '\0') {
        win_print(0, "UNKNOWN COMMAND. TYPE HELP\n");
    }
}

/* --- Точка входа командной оболочки (Task 4) --- */
void _start(void) {
    char cmd_buf[48];
    int len = 0;

    refresh_file_manager();
    win_print(0, "WELCOME TO MICROKERNEL OS!\n");
    win_print(0, "TYPE HELP FOR COMMANDS\n\n> ");

    message_t msg;
    for (;;) {
        sys_ipc_recv(&msg);

        if (msg.cmd == 20) {
            char c = (char)msg.arg1;

            if (c == '\n') {
                win_print(0, "\n");
                cmd_buf[len] = '\0';
                execute_command(cmd_buf);
                len = 0;
                win_print(0, "> ");
            }
            else if (c == '\b') {
                if (len > 0) {
                    len--;
                    win_print(0, "\b");
                }
            }
            else if (c >= ' ' && len < (int)(sizeof(cmd_buf) - 1)) {
                cmd_buf[len++] = c;
                char tmp[2] = { c, '\0' };
                win_print(0, tmp);
            }
        }
    }
}