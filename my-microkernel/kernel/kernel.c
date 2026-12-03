#include <stdint.h>
#include <stddef.h>
#include "limine.h"

/* --- Запросы к загрузчику Limine --- */
__attribute__((used, section(".limine_requests")))
static volatile LIMINE_BASE_REVISION(3);

__attribute__((used, section(".limine_requests")))
static volatile struct limine_framebuffer_request fb_req = {
    .id = LIMINE_FRAMEBUFFER_REQUEST, .revision = 0
};

__attribute__((used, section(".limine_requests")))
static volatile struct limine_module_request mod_req = {
    .id = LIMINE_MODULE_REQUEST, .revision = 0
};

__attribute__((used, section(".limine_requests")))
static volatile struct limine_hhdm_request hhdm_req = {
    .id = LIMINE_HHDM_REQUEST, .revision = 0
};

__attribute__((used, section(".limine_requests")))
static volatile struct limine_memmap_request memmap_req = {
    .id = LIMINE_MEMMAP_REQUEST, .revision = 0
};

__attribute__((used, section(".limine_requests_start")))
static volatile LIMINE_REQUESTS_START_MARKER;

__attribute__((used, section(".limine_requests_end")))
static volatile LIMINE_REQUESTS_END_MARKER;

/* --- Низкоуровневый ввод-вывод (порты x86) --- */
static inline void outb(uint16_t port, uint8_t val) {
    asm volatile ("outb %0, %1" :: "a"(val), "Nd"(port));
}

static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    asm volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline void io_wait(void) {
    outb(0x80, 0);
}

/* --- Менеджер физических страниц (PMM) --- */
#define PAGE_SIZE 4096ULL

static uint64_t next_free_phys = 0;
static uint64_t current_region_end = 0;
static size_t next_memmap_idx = 0;

static void advance_pmm_region(void) {
    struct limine_memmap_response *mm = memmap_req.response;
    if (!mm) {
        next_free_phys = 0;
        current_region_end = 0;
        return;
    }

    while (next_memmap_idx < mm->entry_count) {
        struct limine_memmap_entry *entry = mm->entries[next_memmap_idx++];
        if (entry->type != LIMINE_MEMMAP_USABLE || entry->length < PAGE_SIZE) {
            continue;
        }

        uint64_t start = entry->base;
        if (start < 0x1000000ULL) {
            start = 0x1000000ULL; // Держимся выше 16 МБ
        }
        start = (start + (PAGE_SIZE - 1ULL)) & ~(PAGE_SIZE - 1ULL);

        uint64_t end = (entry->base + entry->length) & ~(PAGE_SIZE - 1ULL);
        if (end > start) {
            next_free_phys = start;
            current_region_end = end;
            return;
        }
    }

    next_free_phys = 0;
    current_region_end = 0;
}

void init_pmm(void) {
    next_memmap_idx = 0;
    advance_pmm_region();
}

uint64_t alloc_phys_page(uint64_t hhdm) {
    while (next_free_phys == 0 || next_free_phys >= current_region_end) {
        advance_pmm_region();
        if (next_free_phys == 0) {
            for (;;) asm volatile ("cli; hlt");
        }
    }

    uint64_t phys = next_free_phys;
    next_free_phys += PAGE_SIZE;

    uint8_t *virt = (uint8_t *)(phys + hhdm);
    for (size_t i = 0; i < PAGE_SIZE; i++) {
        virt[i] = 0;
    }
    return phys;
}

/* --- Маппинг виртуальных страниц (VMM) в 4-уровневой таблице x86_64 --- */
void map_page(uint64_t vaddr, uint64_t paddr, uint64_t hhdm) {
    uint64_t cr3;
    asm volatile ("mov %%cr3, %0" : "=r"(cr3));
    uint64_t *pml4 = (uint64_t *)((cr3 & ~0xFFFULL) + hhdm);

    size_t idx[4] = {
        (vaddr >> 39) & 0x1FFULL,
        (vaddr >> 30) & 0x1FFULL,
        (vaddr >> 21) & 0x1FFULL,
        (vaddr >> 12) & 0x1FFULL
    };

    uint64_t *table = pml4;
    for (int level = 0; level < 3; level++) {
        if (!(table[idx[level]] & 1ULL)) {
            uint64_t new_tbl_phys = alloc_phys_page(hhdm);
            table[idx[level]] = new_tbl_phys | 0x3ULL; // Present + Writable
        }
        table = (uint64_t *)((table[idx[level]] & ~0xFFFULL) + hhdm);
    }

    table[idx[3]] = (paddr & ~0xFFFULL) | 0x3ULL;
    asm volatile ("invlpg (%0)" :: "r"(vaddr) : "memory");
}

/* --- Заголовки формата ELF64 --- */
typedef struct {
    uint8_t  e_ident[16];
    uint16_t e_type, e_machine;
    uint32_t e_version;
    uint64_t e_entry, e_phoff, e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize, e_phentsize, e_phnum, e_shentsize, e_shnum, e_shstrndx;
} Elf64_Ehdr;

typedef struct {
    uint32_t p_type, p_flags;
    uint64_t p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_align;
} Elf64_Phdr;

/* --- IPC и планировщик задач --- */
typedef struct {
    int sender_id;
    uint64_t cmd, arg1, arg2, arg3;
} message_t;

#define MAX_TASKS 8
#define STACK_U64_COUNT 4096 // 4096 * 8 байт = 32 КБ на стек задачи

typedef enum { READY, BLOCKED_RECV } state_t;

typedef struct {
    uint64_t rsp;
    state_t state;
    message_t inbox;
    int has_msg;
    uint64_t stack[STACK_U64_COUNT];
} task_t;

static task_t tasks[MAX_TASKS];
static int current_task = 0;
static int task_count = 0;

/* --- Кольцевые буферы ввода для PS/2 --- */
#define INPUT_RING_SIZE 128

typedef struct {
    uint8_t buf[INPUT_RING_SIZE];
    volatile uint16_t head;
    volatile uint16_t tail;
} byte_ring_t;

static byte_ring_t kbd_ring = { .head = 0, .tail = 0 };
static byte_ring_t mouse_ring = { .head = 0, .tail = 0 };

static void ring_push(byte_ring_t *r, uint8_t val) {
    uint16_t next = (r->head + 1) % INPUT_RING_SIZE;
    if (next != r->tail) {
        r->buf[r->head] = val;
        r->head = next;
    }
}

static int ring_pop(byte_ring_t *r, uint8_t *out) {
    if (r->head == r->tail) return 0;
    *out = r->buf[r->tail];
    r->tail = (r->tail + 1) % INPUT_RING_SIZE;
    return 1;
}

static void flush_input_to_task(int task_id, byte_ring_t *r, uint64_t cmd) {
    uint8_t byte;
    if (task_count > task_id && !tasks[task_id].has_msg && ring_pop(r, &byte)) {
        tasks[task_id].inbox = (message_t){
            .sender_id = -1,
            .cmd = cmd,
            .arg1 = byte,
            .arg2 = 0,
            .arg3 = 0
        };
        tasks[task_id].has_msg = 1;
        if (tasks[task_id].state == BLOCKED_RECV) {
            tasks[task_id].state = READY;
        }
    }
}

__attribute__((naked)) void switch_context(uint64_t *old_rsp, uint64_t new_rsp) {
    asm volatile (
        "push %%rbp; push %%rbx; push %%r12; push %%r13; push %%r14; push %%r15\n\t"
        "mov %%rsp, (%%rdi)\n\t"
        "mov %%rsi, %%rsp\n\t"
        "pop %%r15; pop %%r14; pop %%r13; pop %%r12; pop %%rbx; pop %%rbp\n\t"
        "ret\n\t" ::: "memory"
    );
}

void yield(void) {
    if (task_count <= 0) {
        asm volatile ("sti; hlt; cli");
        return;
    }

    int prev = current_task;
    int checked = 0;

    do {
        current_task = (current_task + 1) % task_count;
        checked++;

        if (checked > task_count && tasks[current_task].state != READY) {
            asm volatile ("sti; hlt; cli");
            checked = 0;
        }
    } while (tasks[current_task].state != READY);

    if (prev != current_task) {
        switch_context(&tasks[prev].rsp, tasks[current_task].rsp);
    }
}

void create_task(uint64_t entry_point) {
    if (task_count >= MAX_TASKS) return;

    task_t *t = &tasks[task_count++];
    t->state = READY;
    t->has_msg = 0;

    uint64_t *sp = (uint64_t *)(((uintptr_t)&t->stack[STACK_U64_COUNT]) & ~0xFULL);
    *--sp = entry_point;
    for (int i = 0; i < 6; i++) {
        *--sp = 0;
    }
    t->rsp = (uint64_t)sp;
}

void ipc_send(int dest, message_t *msg) {
    if (dest < 0 || dest >= task_count || !msg) return;

    while (tasks[dest].has_msg) {
        yield();
    }

    tasks[dest].inbox = *msg;
    tasks[dest].inbox.sender_id = current_task;
    tasks[dest].has_msg = 1;

    if (tasks[dest].state == BLOCKED_RECV) {
        tasks[dest].state = READY;
    }
    yield();
}

void ipc_recv(message_t *out) {
    if (!out) return;

    if (current_task == 1) {
        flush_input_to_task(1, &mouse_ring, 11);
    } else if (current_task == 2) {
        flush_input_to_task(2, &kbd_ring, 10);
    }

    while (!tasks[current_task].has_msg) {
        tasks[current_task].state = BLOCKED_RECV;
        yield();
        if (current_task == 1) {
            flush_input_to_task(1, &mouse_ring, 11);
        } else if (current_task == 2) {
            flush_input_to_task(2, &kbd_ring, 10);
        }
    }

    tasks[current_task].has_msg = 0;
    *out = tasks[current_task].inbox;

    if (current_task == 1) {
        flush_input_to_task(1, &mouse_ring, 11);
    } else if (current_task == 2) {
        flush_input_to_task(2, &kbd_ring, 10);
    }
}

/* --- Инициализация PIC и PS/2-мыши (контроллер 8042) --- */
static void ps2_wait_write(void) {
    for (int i = 0; i < 100000; i++) {
        if ((inb(0x64) & 0x02) == 0) return;
    }
}

static void ps2_wait_read(void) {
    for (int i = 0; i < 100000; i++) {
        if ((inb(0x64) & 0x01) != 0) return;
    }
}

static void ps2_write_cmd(uint8_t cmd) {
    ps2_wait_write();
    outb(0x64, cmd);
}

static void ps2_write_data(uint8_t data) {
    ps2_wait_write();
    outb(0x60, data);
}

static uint8_t ps2_read_data(void) {
    ps2_wait_read();
    return inb(0x60);
}

void init_pic(void) {
    outb(0x20, 0x11); io_wait();
    outb(0xA0, 0x11); io_wait();
    outb(0x21, 0x20); io_wait(); // IRQ 0..7 -> 0x20..0x27
    outb(0xA1, 0x28); io_wait(); // IRQ 8..15 -> 0x28..0x2F
    outb(0x21, 0x04); io_wait();
    outb(0xA1, 0x02); io_wait();
    outb(0x21, 0x01); io_wait();
    outb(0xA1, 0x01); io_wait();

    outb(0x21, 0xF9); // Разрешаем IRQ 1 (клавиатура) и IRQ 2 (каскад PIC2)
    outb(0xA1, 0xEF); // Разрешаем IRQ 12 (PS/2 мышь)
}

void init_mouse_hw(void) {
    ps2_write_cmd(0xA8); // Активируем второй порт PS/2 (мышь)
    ps2_write_cmd(0x20); // Запрашиваем байт конфигурации контроллера 8042
    uint8_t status = ps2_read_data() | 0x02; // Включаем генерацию IRQ 12
    ps2_write_cmd(0x60); // Записываем байт конфигурации
    ps2_write_data(status);

    ps2_write_cmd(0xD4);  // Следующий байт пойдёт мыши
    ps2_write_data(0xF4); // Enable Data Reporting
    (void)ps2_read_data(); // Подтверждение ACK (0xFA)
}

/* --- Таблица дескрипторов прерываний (IDT) --- */
struct idt_entry {
    uint16_t offset_low, selector;
    uint8_t  ist, type_attr;
    uint16_t offset_mid;
    uint32_t offset_high, zero;
} __attribute__((packed));

struct idtr {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed));

static struct idt_entry idt[256];

/* IRQ 1: Клавиатура */
void keyboard_irq_handler_c(void) {
    uint8_t scancode = inb(0x60);
    ring_push(&kbd_ring, scancode);
    flush_input_to_task(2, &kbd_ring, 10);
    outb(0x20, 0x20); // EOI Master PIC
}

__attribute__((naked)) void isr_keyboard(void) {
    asm volatile (
        "push %%rax; push %%rcx; push %%rdx; push %%rsi; push %%rdi; push %%r8; push %%r9; push %%r10; push %%r11\n\t"
        "call keyboard_irq_handler_c\n\t"
        "pop %%r11; pop %%r10; pop %%r9; pop %%r8; pop %%rdi; pop %%rsi; pop %%rdx; pop %%rcx; pop %%rax\n\t"
        "iretq\n\t"
    );
}

/* IRQ 12: Мышь */
void mouse_irq_handler_c(void) {
    uint8_t data = inb(0x60);
    ring_push(&mouse_ring, data);
    flush_input_to_task(1, &mouse_ring, 11);
    outb(0xA0, 0x20); // EOI Slave PIC
    outb(0x20, 0x20); // EOI Master PIC
}

__attribute__((naked)) void isr_mouse(void) {
    asm volatile (
        "push %%rax; push %%rcx; push %%rdx; push %%rsi; push %%rdi; push %%r8; push %%r9; push %%r10; push %%r11\n\t"
        "call mouse_irq_handler_c\n\t"
        "pop %%r11; pop %%r10; pop %%r9; pop %%r8; pop %%rdi; pop %%rsi; pop %%rdx; pop %%rcx; pop %%rax\n\t"
        "iretq\n\t"
    );
}

/* Системные вызовы int 0x80: RAX = num, RDI = arg1, RSI = arg2 */
void syscall_handler_c(uint64_t num, uint64_t arg1, uint64_t arg2) {
    if (num == 1) {
        ipc_recv((message_t *)arg1);
    } else if (num == 2) {
        ipc_send((int)arg1, (message_t *)arg2);
    }
}

__attribute__((naked)) void isr_syscall(void) {
    asm volatile (
        "push %%rcx; push %%rdx; push %%rsi; push %%rdi; push %%r8; push %%r9; push %%r10; push %%r11\n\t"
        "mov %%rax, %%rdi\n\t"     // num -> 1-й аргумент (RDI)
        "mov 32(%%rsp), %%rsi\n\t" // исходный RDI (arg1) -> 2-й аргумент (RSI)
        "mov 40(%%rsp), %%rdx\n\t" // исходный RSI (arg2) -> 3-й аргумент (RDX)
        "call syscall_handler_c\n\t"
        "pop %%r11; pop %%r10; pop %%r9; pop %%r8; pop %%rdi; pop %%rsi; pop %%rdx; pop %%rcx\n\t"
        "iretq\n\t"
    );
}

void set_idt_gate(int vec, void *handler) {
    uint64_t addr = (uint64_t)handler;
    idt[vec] = (struct idt_entry){
        .offset_low  = addr & 0xFFFFULL,
        .selector    = 0x28,
        .ist         = 0,
        .type_attr   = 0x8E,
        .offset_mid  = (addr >> 16) & 0xFFFFULL,
        .offset_high = (addr >> 32) & 0xFFFFFFFFULL,
        .zero        = 0
    };
}

void init_idt(void) {
    set_idt_gate(0x21, isr_keyboard);
    set_idt_gate(0x2C, isr_mouse);
    set_idt_gate(0x80, isr_syscall);

    struct idtr desc = {
        .limit = sizeof(idt) - 1,
        .base = (uint64_t)&idt[0]
    };
    asm volatile ("lidt %0" :: "m"(desc));
}

/* --- Загрузчик внешних ELF64-модулей --- */
uint64_t load_elf_module(struct limine_file *mod, uint64_t hhdm) {
    if (!mod || !mod->address) return 0;

    Elf64_Ehdr *ehdr = (Elf64_Ehdr *)mod->address;
    Elf64_Phdr *phdr = (Elf64_Phdr *)((uint8_t *)mod->address + ehdr->e_phoff);

    for (uint16_t i = 0; i < ehdr->e_phnum; i++) {
        if (phdr[i].p_type == 1) { // PT_LOAD
            uint64_t vaddr_start = phdr[i].p_vaddr & ~(PAGE_SIZE - 1ULL);
            uint64_t vaddr_end   = (phdr[i].p_vaddr + phdr[i].p_memsz + PAGE_SIZE - 1ULL) & ~(PAGE_SIZE - 1ULL);

            for (uint64_t v = vaddr_start; v < vaddr_end; v += PAGE_SIZE) {
                uint64_t phys = alloc_phys_page(hhdm);
                map_page(v, phys, hhdm);
            }

            uint8_t *dest = (uint8_t *)phdr[i].p_vaddr;
            const uint8_t *src = (const uint8_t *)mod->address + phdr[i].p_offset;

            for (uint64_t j = 0; j < phdr[i].p_filesz; j++) {
                dest[j] = src[j];
            }
            for (uint64_t j = phdr[i].p_filesz; j < phdr[i].p_memsz; j++) {
                dest[j] = 0;
            }
        }
    }

    return ehdr->e_entry;
}

/* --- Точка входа в микроядро --- */
void _start(void) {
    if (LIMINE_BASE_REVISION_SUPPORTED == 0) {
        for (;;) asm volatile ("cli; hlt");
    }

    if (!hhdm_req.response || !memmap_req.response) {
        for (;;) asm volatile ("cli; hlt");
    }

    uint64_t hhdm = hhdm_req.response->offset;

    init_pmm();
    init_pic();
    init_mouse_hw();
    init_idt();

    if (mod_req.response) {
        struct limine_module_response *mods = mod_req.response;
        for (uint64_t i = 0; i < mods->module_count && i < MAX_TASKS; i++) {
            uint64_t entry = load_elf_module(mods->modules[i], hhdm);
            if (entry != 0) {
                create_task(entry);
            }
        }
    }

    if (fb_req.response && fb_req.response->framebuffer_count > 0 && task_count > 0) {
        struct limine_framebuffer *fb = fb_req.response->framebuffers[0];
        tasks[0].inbox = (message_t){
            .sender_id = -1,
            .cmd  = 1,
            .arg1 = (uint64_t)fb->address,
            .arg2 = fb->pitch,
            .arg3 = (fb->height << 32) | (fb->width & 0xFFFFFFFFULL)
        };
        tasks[0].has_msg = 1;
    }

    if (task_count > 0) {
        asm volatile ("sti");
        asm volatile (
            "mov %0, %%rsp\n\t"
            "pop %%r15; pop %%r14; pop %%r13; pop %%r12; pop %%rbx; pop %%rbp\n\t"
            "ret\n\t"
            :: "r"(tasks[0].rsp)
        );
    }

    for (;;) asm volatile ("cli; hlt");
}
