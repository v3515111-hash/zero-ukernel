#include <stdint.h>
#include <stddef.h>

/* --- Единая структура IPC-сообщения --- */
typedef struct {
    int sender_id;
    uint64_t cmd;
    uint64_t arg1;
    uint64_t arg2;
    uint64_t arg3;
} message_t;

/* --- Системные вызовы микроядра (int 0x80) --- */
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

/* --- Хранилище файлов в оперативной памяти (RamFS) --- */
#define MAX_FILES 16
#define NAME_MAX  16
#define DATA_MAX  128

typedef struct {
    int used;
    char name[NAME_MAX];
    char data[DATA_MAX];
} file_t;

static file_t files[MAX_FILES];

/* --- Базовые строковые функции (без libc) --- */
static void str_copy(char *dst, const char *src, int max) {
    int i = 0;
    if (!dst || max <= 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    while (src[i] && i < max - 1) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

static int str_eq(const char *a, const char *b) {
    if (!a || !b) return 0;
    while (*a && *b) {
        if (*a++ != *b++) return 0;
    }
    return *a == *b;
}

static int find_file_index(const char *fname) {
    for (int i = 0; i < MAX_FILES; i++) {
        if (files[i].used && str_eq(files[i].name, fname)) {
            return i;
        }
    }
    return -1;
}

static int find_free_slot(void) {
    for (int i = 0; i < MAX_FILES; i++) {
        if (!files[i].used) {
            return i;
        }
    }
    return -1;
}

/* --- Точка входа сервера файловой системы (Task 3) --- */
void _start(void) {
    files[0].used = 1;
    str_copy(files[0].name, "README.TXT", NAME_MAX);
    str_copy(files[0].data, "HELLO FROM MICROKERNEL VFS!", DATA_MAX);

    files[1].used = 1;
    str_copy(files[1].name, "VERSION.CFG", NAME_MAX);
    str_copy(files[1].data, "OS VERSION 0.3 GUI + VFS", DATA_MAX);

    message_t msg;
    for (;;) {
        sys_ipc_recv(&msg);
        int client = msg.sender_id;
        if (client < 0) continue;

        if (msg.cmd == 30) {
            // CMD_LIST: отправляем клиенту имена всех активных файлов
            for (int i = 0; i < MAX_FILES; i++) {
                if (files[i].used) {
                    message_t rep = {
                        .sender_id = 0,
                        .cmd = 31,
                        .arg1 = (uint64_t)files[i].name,
                        .arg2 = 0,
                        .arg3 = 0
                    };
                    sys_ipc_send(client, &rep);
                }
            }
            message_t end = {
                .sender_id = 0,
                .cmd = 32,
                .arg1 = 0,
                .arg2 = 0,
                .arg3 = 0
            };
            sys_ipc_send(client, &end);
        }
        else if (msg.cmd == 33) {
            // CMD_READ: поиск файла по имени (arg1)
            const char *fname = (const char *)msg.arg1;
            int idx = find_file_index(fname);
            const char *payload = (idx >= 0) ? files[idx].data : "ERROR: FILE NOT FOUND";

            message_t rep = {
                .sender_id = 0,
                .cmd = 34,
                .arg1 = (uint64_t)payload,
                .arg2 = (uint64_t)(idx >= 0 ? 0 : 1),
                .arg3 = 0
            };
            sys_ipc_send(client, &rep);
        }
        else if (msg.cmd == 35) {
            // CMD_CREATE: создание или обновление файла (arg1 = имя, arg2 = данные)
            const char *fname = (const char *)msg.arg1;
            const char *fdata = (const char *)msg.arg2;
            uint64_t status = 1;

            if (fname && fname[0] != '\0') {
                int idx = find_file_index(fname);
                if (idx < 0) {
                    idx = find_free_slot();
                }
                if (idx >= 0) {
                    files[idx].used = 1;
                    str_copy(files[idx].name, fname, NAME_MAX);
                    str_copy(files[idx].data, fdata, DATA_MAX);
                    status = 0;
                }
            }

            message_t ok = {
                .sender_id = 0,
                .cmd = 36,
                .arg1 = status,
                .arg2 = 0,
                .arg3 = 0
            };
            sys_ipc_send(client, &ok);
        }
        else if (msg.cmd == 37) {
            // CMD_DELETE: удаление файла по имени (arg1)
            const char *fname = (const char *)msg.arg1;
            int idx = find_file_index(fname);
            uint64_t status = 1;

            if (idx >= 0) {
                files[idx].used = 0;
                files[idx].name[0] = '\0';
                files[idx].data[0] = '\0';
                status = 0;
            }

            message_t ok = {
                .sender_id = 0,
                .cmd = 36,
                .arg1 = status,
                .arg2 = 0,
                .arg3 = 0
            };
            sys_ipc_send(client, &ok);
        }
    }
}