/*
 * vice_stubs.c - Stub implementations of VICE functions for testing
 *
 * This file provides minimal stub implementations of VICE functions
 * needed to link MCP tests without requiring the full VICE runtime.
 *
 * NOTE: This uses forward declarations to avoid complex VICE header dependencies.
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stdint.h>
#include <time.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>
#include <pthread.h>

/* Forward declarations - avoid including VICE headers */
typedef signed int log_t;

/* Joystick constants from joyport/joystick.h */
#define JOYSTICK_DIRECTION_UP    1
#define JOYSTICK_DIRECTION_DOWN  2
#define JOYSTICK_DIRECTION_LEFT  4
#define JOYSTICK_DIRECTION_RIGHT 8

/* VHK key codes from arch/shared/hotkeys/vhkkeysyms.h */
#define VHK_KEY_BackSpace               0xff08
#define VHK_KEY_Tab                     0xff09
#define VHK_KEY_Return                  0xff0d
#define VHK_KEY_Escape                  0xff1b
#define VHK_KEY_Delete                  0xffff
#define VHK_KEY_Home                    0xff50
#define VHK_KEY_Left                    0xff51
#define VHK_KEY_Up                      0xff52
#define VHK_KEY_Right                   0xff53
#define VHK_KEY_Down                    0xff54
#define VHK_KEY_End                     0xff57
#define VHK_KEY_F1                      0xffbe
#define VHK_KEY_F2                      0xffbf
#define VHK_KEY_F3                      0xffc0
#define VHK_KEY_F4                      0xffc1
#define VHK_KEY_F5                      0xffc2
#define VHK_KEY_F6                      0xffc3
#define VHK_KEY_F7                      0xffc4
#define VHK_KEY_F8                      0xffc5

/* VHK modifiers from arch/shared/hotkeys/vhkkeysyms.h */
#define VHK_MOD_NONE    0x0000
#define VHK_MOD_ALT     0x0001
#define VHK_MOD_COMMAND 0x0002
#define VHK_MOD_CONTROL 0x0004
#define VHK_MOD_SHIFT   0x0040
#define VHK_MOD_META    0x0010

/* MOS6510 register structure (minimal definition for stubs) */
struct mos6510_regs_s {
    unsigned int pc;
    uint8_t a, x, y, sp, p, n, z;
};

struct mos6510_regs_s maincpu_regs;

/* Log system stubs */
log_t log_open(const char *id)
{
    (void)id;
    return 0;
}

int log_message(log_t log, const char *format, ...)
{
    (void)log;
    (void)format;
    return 0;
}

int log_error(log_t log, const char *format, ...)
{
    (void)log;
    (void)format;
    return 0;
}

int log_warning(log_t log, const char *format, ...)
{
    (void)log;
    (void)format;
    return 0;
}

/* Machine name stub */
extern int machine_class;
const char *machine_get_name(void)
{
    switch (machine_class) {
        case 1:    return "C64";      /* VICE_MACHINE_C64 */
        case 256:  return "C64SC";    /* VICE_MACHINE_C64SC */
        case 2:    return "C128";     /* VICE_MACHINE_C128 */
        case 4:    return "VIC20";    /* VICE_MACHINE_VIC20 */
        case 64:   return "PLUS4";    /* VICE_MACHINE_PLUS4 */
        case 8:    return "PET";      /* VICE_MACHINE_PET */
        case 16:   return "CBM-II-5x0"; /* VICE_MACHINE_CBM5x0 */
        case 32:   return "CBM-II";   /* VICE_MACHINE_CBM6x0 */
        case 128:  return "C64DTV";   /* VICE_MACHINE_C64DTV */
        case 1024: return "SCPU64";   /* VICE_MACHINE_SCPU64 */
        case 512:  return "VSID";     /* VICE_MACHINE_VSID */
        default:   return "UNKNOWN";
    }
}

/* Memory search test support - forward declaration and storage */
static void test_memory_init(void);
static uint8_t test_memory_buffer[65536];
static int test_memory_buffer_initialized = 0;
static uint8_t test_io_memory_buffer[0x1000];
static int test_io_memory_enabled = 0;

/* Memory stubs */
uint8_t mem_read(uint16_t addr)
{
    if (!test_memory_buffer_initialized) {
        test_memory_init();
    }
    return test_memory_buffer[addr];
}

void mem_store(uint16_t addr, uint8_t value)
{
    if (!test_memory_buffer_initialized) {
        test_memory_init();
    }
    test_memory_buffer[addr] = value;
}

/* Memory bank stubs */
static const char *test_bank_names[] = { "default", "ram", "rom", "io", NULL };
static const int test_bank_numbers[] = { 0, 1, 2, 3 };

const char **mem_bank_list(void)
{
    return test_bank_names;
}

const int *mem_bank_list_nos(void)
{
    return test_bank_numbers;
}

int mem_bank_from_name(const char *name)
{
    int i;
    for (i = 0; test_bank_names[i] != NULL; i++) {
        if (strcmp(test_bank_names[i], name) == 0) {
            return test_bank_numbers[i];
        }
    }
    return -1;  /* Not found */
}

/* Bank 2 is "rom": with test char ROM enabled, $D000-$DFFF reads it. */
static uint8_t test_chargen_buffer[0x1000];
static int test_chargen_enabled = 0;

void test_chargen_set_byte(uint16_t offset, uint8_t value)
{
    if (!test_chargen_enabled) {
        memset(test_chargen_buffer, 0, sizeof(test_chargen_buffer));
        test_chargen_enabled = 1;
    }
    test_chargen_buffer[offset & 0x0FFF] = value;
}

void test_chargen_disable(void)
{
    test_chargen_enabled = 0;
}

/* When set, bank 0 (the CPU view) shows the I/O buffer at $D000-$DFFF, as
 * on a C64 with I/O banked in; bank 1 ("ram") always shows RAM. */
static int test_cpu_sees_io = 0;

void test_set_cpu_sees_io(int on)
{
    test_cpu_sees_io = on;
}

uint8_t mem_bank_peek(int bank, uint16_t addr, void *context)
{
    (void)context;
    if ((bank == 3 || (bank == 0 && test_cpu_sees_io))
        && test_io_memory_enabled && addr >= 0xD000 && addr < 0xE000) {
        return test_io_memory_buffer[addr - 0xD000];
    }
    if (bank == 2 && test_chargen_enabled && addr >= 0xD000 && addr < 0xE000) {
        return test_chargen_buffer[addr - 0xD000];
    }
    if (!test_memory_buffer_initialized) {
        test_memory_init();
    }
    return test_memory_buffer[addr];
}

/* Bank 3 is "io": with test I/O memory enabled, $D000-$DFFF writes land in
 * the I/O buffer, as mem_bank_peek reads them; otherwise they hit RAM. */
void mem_bank_write(int bank, uint16_t addr, uint8_t byte, void *context)
{
    (void)context;
    if (bank == 3 && test_io_memory_enabled && addr >= 0xD000 && addr < 0xE000) {
        test_io_memory_buffer[addr - 0xD000] = byte;
        return;
    }
    if (!test_memory_buffer_initialized) {
        test_memory_init();
    }
    test_memory_buffer[addr] = byte;
}

/* CPU register stubs */
unsigned int maincpu_get_pc(void) { return 0; }
unsigned int maincpu_get_a(void) { return 0; }
unsigned int maincpu_get_x(void) { return 0; }
unsigned int maincpu_get_y(void) { return 0; }
unsigned int maincpu_get_sp(void) { return 0; }

void maincpu_set_pc(int val) { (void)val; }
void maincpu_set_a(int val) { (void)val; }
void maincpu_set_x(int val) { (void)val; }
void maincpu_set_y(int val) { (void)val; }
void maincpu_set_sp(int val) { (void)val; }
void maincpu_set_sign(int val) { (void)val; }
void maincpu_set_zero(int val) { (void)val; }
void maincpu_set_carry(int val) { (void)val; }
void maincpu_set_interrupt(int val) { (void)val; }
void maincpu_set_overflow(int val) { (void)val; }
void maincpu_set_break(int val) { (void)val; }
void maincpu_set_decimal(int val) { (void)val; }

/* Phase 3.1: Keyboard and Joystick stubs */
int kbdbuf_feed_string(const char *s)
{
    (void)s;
    return 0;  /* Return 0 on success, -1 on failure */
}

int kbdbuf_feed(const char *s)
{
    (void)s;
    return 0;
}

static int test_key_presses = 0;

void keyboard_key_pressed(signed long key, int mod)
{
    (void)key;
    (void)mod;
    test_key_presses++;
}

int test_keyboard_key_presses(void)
{
    return test_key_presses;
}

static int test_key_releases = 0;

void keyboard_key_released(signed long key, int mod)
{
    (void)key;
    (void)mod;
    test_key_releases++;
}

int test_keyboard_key_releases(void)
{
    return test_key_releases;
}

/* Vsync callback stub - used for keyboard auto-release and frame advance.
 * Nothing runs the callbacks on its own: they are queued, and the frame
 * advance tests run the vsync themselves with test_vsync_run_oldest(),
 * from a thread standing in for the emulator's. */
typedef void (*vsync_callback_func_t)(void *param);

#define TEST_VSYNC_QUEUE_MAX 64

static struct {
    vsync_callback_func_t func;
    void *param;
} test_vsync_queue[TEST_VSYNC_QUEUE_MAX];
static int test_vsync_queued = 0;
static pthread_mutex_t test_vsync_mutex = PTHREAD_MUTEX_INITIALIZER;

void vsync_on_vsync_do(vsync_callback_func_t callback_func, void *callback_param)
{
    pthread_mutex_lock(&test_vsync_mutex);
    if (test_vsync_queued < TEST_VSYNC_QUEUE_MAX) {
        test_vsync_queue[test_vsync_queued].func = callback_func;
        test_vsync_queue[test_vsync_queued].param = callback_param;
        test_vsync_queued++;
    }
    pthread_mutex_unlock(&test_vsync_mutex);
}

/* Test helper: number of callbacks queued and not yet run */
int test_vsync_pending(void)
{
    int pending;

    pthread_mutex_lock(&test_vsync_mutex);
    pending = test_vsync_queued;
    pthread_mutex_unlock(&test_vsync_mutex);
    return pending;
}

/* Test helper: run the oldest queued callback, as a vsync would */
void test_vsync_run_oldest(void)
{
    vsync_callback_func_t func;
    void *param;

    pthread_mutex_lock(&test_vsync_mutex);
    if (test_vsync_queued == 0) {
        pthread_mutex_unlock(&test_vsync_mutex);
        return;
    }
    func = test_vsync_queue[0].func;
    param = test_vsync_queue[0].param;
    test_vsync_queued--;
    memmove(&test_vsync_queue[0], &test_vsync_queue[1],
            (size_t)test_vsync_queued * sizeof(test_vsync_queue[0]));
    pthread_mutex_unlock(&test_vsync_mutex);

    func(param);
}

/* Test helper: one vsync, the way the emulator runs it. vsync_do_vsync()
 * calls execute_vsync_callbacks(), which loops until the queue is empty, so
 * a callback that queues another runs it again in the same vsync. The guard
 * keeps a self-registering callback from hanging the suite. Returns how many
 * callbacks ran. */
#define TEST_VSYNC_DRAIN_MAX 4096

int test_vsync_run_drain(void)
{
    int ran = 0;

    while (test_vsync_pending() > 0) {
        test_vsync_run_oldest();
        if (++ran >= TEST_VSYNC_DRAIN_MAX) {
            break;
        }
    }
    return ran;
}

/* Test helper: drop every queued callback */
void test_vsync_reset(void)
{
    pthread_mutex_lock(&test_vsync_mutex);
    test_vsync_queued = 0;
    pthread_mutex_unlock(&test_vsync_mutex);
}

/* Per-frame callback stub, as vsync_on_frame_do() registers them. The
 * callback stays registered, and test_vsync_frame() runs it once per
 * completed video frame. It is not queued from inside a callback. */
#define TEST_FRAME_CALLBACKS_MAX 16

static struct {
    vsync_callback_func_t func;
    void *param;
} test_frame_callbacks[TEST_FRAME_CALLBACKS_MAX];
static int test_frame_callback_count = 0;

void vsync_on_frame_do(vsync_callback_func_t callback_func, void *callback_param)
{
    int i;

    pthread_mutex_lock(&test_vsync_mutex);
    for (i = 0; i < test_frame_callback_count; i++) {
        if (test_frame_callbacks[i].func == callback_func &&
            test_frame_callbacks[i].param == callback_param) {
            pthread_mutex_unlock(&test_vsync_mutex);
            return;
        }
    }
    if (test_frame_callback_count < TEST_FRAME_CALLBACKS_MAX) {
        test_frame_callbacks[test_frame_callback_count].func = callback_func;
        test_frame_callbacks[test_frame_callback_count].param = callback_param;
        test_frame_callback_count++;
    }
    pthread_mutex_unlock(&test_vsync_mutex);
}

/* Test helper: one completed video frame. Runs the per-frame callbacks once
 * and keeps them registered, as vsync_do_vsync() does. */
void test_vsync_frame(void)
{
    vsync_callback_func_t func[TEST_FRAME_CALLBACKS_MAX];
    void *param[TEST_FRAME_CALLBACKS_MAX];
    int i, count;

    pthread_mutex_lock(&test_vsync_mutex);
    count = test_frame_callback_count;
    for (i = 0; i < count; i++) {
        func[i] = test_frame_callbacks[i].func;
        param[i] = test_frame_callbacks[i].param;
    }
    pthread_mutex_unlock(&test_vsync_mutex);

    for (i = 0; i < count; i++) {
        func[i](param[i]);
    }
}

/* Vsync warp mode stubs - WarpMode is not a VICE resource, uses vsync API */
static int stub_warp_mode = 0;
void vsync_set_warp_mode(int val) { stub_warp_mode = val ? 1 : 0; }
int vsync_get_warp_mode(void) { return stub_warp_mode; }

void joystick_set_value_absolute(unsigned int joyport, uint16_t value)
{
    (void)joyport;
    (void)value;
}

/* The value each control port was last set to, as the guest would read it */
static uint16_t test_joystick_value[2];

void joystick_set_value_absolute_now(unsigned int joyport, uint16_t value)
{
    if (joyport < 2) {
        test_joystick_value[joyport] = value;
    }
}

/* Test helper: the value joystick port `joyport` (0-based) holds now */
uint16_t test_joystick_get_value(unsigned int joyport)
{
    return joyport < 2 ? test_joystick_value[joyport] : 0;
}

static int paddle_set_calls;
static int paddle_port;
static uint8_t paddle_x, paddle_y;

int joyport_set_paddle_values(int port, uint8_t x, uint8_t y)
{
    paddle_set_calls++;
    paddle_port = port;
    paddle_x = x;
    paddle_y = y;
    return 0;
}

void test_paddle_reset(void) { paddle_set_calls = 0; }
int test_paddle_set_calls(void) { return paddle_set_calls; }
int test_paddle_port(void) { return paddle_port; }
int test_paddle_x(void) { return paddle_x; }
int test_paddle_y(void) { return paddle_y; }

/* Phase 2.4: Disk management stubs */
int file_system_attach_disk(unsigned int unit, unsigned int drive, const char *filename)
{
    (void)unit;
    (void)drive;
    (void)filename;
    return 0;
}

void file_system_detach_disk(unsigned int unit, unsigned int drive)
{
    (void)unit;
    (void)drive;
}

void *file_system_get_vdrive(unsigned int unit)
{
    (void)unit;
    return NULL;
}

void *diskcontents_block_read(void *vdrive, unsigned int track)
{
    (void)vdrive;
    (void)track;
    return NULL;
}

char *image_contents_to_string(void *contents, char charset)
{
    (void)contents;
    (void)charset;
    return NULL;
}

char *image_contents_filename_to_string(void *file, char charset)
{
    (void)file;
    (void)charset;
    return NULL;
}

char *image_contents_filetype_to_string(void *file, char charset)
{
    (void)file;
    (void)charset;
    return NULL;
}

void image_contents_destroy(void *contents)
{
    (void)contents;
}

void lib_free(void *ptr)
{
    free(ptr);
}

void *lib_malloc(size_t size)
{
    return malloc(size);
}

char *lib_strdup(const char *str)
{
    if (str == NULL) return NULL;
    size_t len = strlen(str) + 1;
    char *dup = malloc(len);
    if (dup != NULL) {
        memcpy(dup, str, len);
    }
    return dup;
}

int util_strncasecmp(const char *s1, const char *s2, size_t n)
{
    return strncasecmp(s1, s2, n);
}

int util_strcasecmp(const char *s1, const char *s2)
{
    return strcasecmp(s1, s2);
}

char *util_concat(const char *s1, ...)
{
    va_list ap;
    const char *p;
    size_t len = 0;
    char *out;

    va_start(ap, s1);
    for (p = s1; p != NULL; p = va_arg(ap, const char *)) {
        len += strlen(p);
    }
    va_end(ap);
    out = malloc(len + 1);
    if (out == NULL) {
        return NULL;
    }
    out[0] = '\0';
    va_start(ap, s1);
    for (p = s1; p != NULL; p = va_arg(ap, const char *)) {
        strcat(out, p);
    }
    va_end(ap);
    return out;
}

/* An executable that exists, for vice.ping's build time */
const char *archdep_program_path(void)
{
    return "/bin/sh";
}

int archdep_rename(const char *oldpath, const char *newpath)
{
    return rename(oldpath, newpath);
}

/* MCP step mode stubs - actual implementations since tests verify flag behavior */
static int test_mcp_step_active = 0;

int mcp_is_step_active(void)
{
    return test_mcp_step_active;
}

void mcp_clear_step_active(void)
{
    test_mcp_step_active = 0;
}

void mcp_set_step_active(int active)
{
    test_mcp_step_active = active;
}

/* A stop vice.execution.pause has asked for and not yet taken; the real
 * state lives in monitor.c, next to the step flag */
static int test_mcp_pause_pending = 0;

int mcp_is_pause_pending(void)
{
    return test_mcp_pause_pending;
}

void mcp_set_pause_pending(int pending)
{
    test_mcp_pause_pending = pending;
}

int vdrive_read_sector(void *vdrive, uint8_t *buf, unsigned int track, unsigned int sector)
{
    (void)vdrive;
    (void)buf;
    (void)track;
    (void)sector;
    return 0;
}

/* Phase 2.5: Display capture stubs. Records the canvas asked for. Returns
 * NULL, or, once a test has enabled them, a distinct dummy per canvas,
 * which only screenshot_save() (that never looks inside) may be given. */
static int test_canvas_requested = -1;
static int test_canvas_dummies_on = 0;
static int test_canvas_dummies[2];

void *machine_video_canvas_get(int num)
{
    test_canvas_requested = num;
    if (test_canvas_dummies_on && num >= 0 && num < 2) {
        return &test_canvas_dummies[num];
    }
    return NULL;
}

/* Test helper: forget the last canvas asked for; dummies on (1) or off (0) */
void test_canvas_reset(int dummies_on)
{
    test_canvas_requested = -1;
    test_canvas_dummies_on = dummies_on;
}

/* Test helper: the canvas last asked for, or -1 if none since the reset */
int test_canvas_last_requested(void)
{
    return test_canvas_requested;
}

int screenshot_save(const char *drvname, const char *filename, void *canvas)
{
    (void)drvname;
    (void)filename;
    (void)canvas;
    return 0;
}

/* =============================================================================
 * Checkpoint/Breakpoint Test Support
 *
 * Provides simulated checkpoint functionality for testing watch_add
 * and other checkpoint-related tools.
 * ============================================================================= */

/* Track checkpoint state for testing */
static int test_checkpoint_counter = 0;
static int test_checkpoint_last_num = -1;
static int test_checkpoint_last_has_condition = 0;
static void *test_checkpoint_last_condition_node = NULL;  /* cond_node_t* */

/* Simulated checkpoint structure for testing
 * MUST match layout of mon_checkpoint_t from mon_breakpoint.h exactly!
 *
 * struct mon_checkpoint_s {
 *     int checknum;           // offset 0
 *     MON_ADDR start_addr;    // offset 4 (MON_ADDR = unsigned int)
 *     MON_ADDR end_addr;      // offset 8
 *     int hit_count;          // offset 12
 *     int ignore_count;       // offset 16
 *     cond_node_t *condition; // offset 20 (24 on 64-bit due to alignment)
 *     char *command;          // offset 28 (32 on 64-bit)
 *     bool stop;              // offset 36 (40 on 64-bit)
 *     bool enabled;           // offset 37 (41 on 64-bit)
 *     bool check_load;
 *     bool check_store;
 *     bool check_exec;
 *     bool temporary;
 * };
 */
typedef struct {
    int checknum;
    unsigned int start_addr;
    unsigned int end_addr;
    int hit_count;
    int ignore_count;
    void *condition;       /* cond_node_t* */
    char *command;
    unsigned char stop;    /* bool - 1 byte */
    unsigned char enabled; /* bool - 1 byte */
    unsigned char check_load;
    unsigned char check_store;
    unsigned char check_exec;
    unsigned char temporary;
} test_checkpoint_t;

/* Storage for simulated checkpoints */
#define MAX_TEST_CHECKPOINTS 64
static test_checkpoint_t test_checkpoints[MAX_TEST_CHECKPOINTS];

/* Reset checkpoint test state */
void test_checkpoint_reset(void)
{
    int i;
    test_checkpoint_counter = 0;
    test_checkpoint_last_num = -1;
    test_checkpoint_last_has_condition = 0;
    test_checkpoint_last_condition_node = NULL;
    for (i = 0; i < MAX_TEST_CHECKPOINTS; i++) {
        test_checkpoints[i].checknum = 0;
        test_checkpoints[i].enabled = 1;  /* Default to enabled */
        test_checkpoints[i].condition = NULL;
    }
}

/* Note: test_checkpoint_groups_reset() is defined in test_mcp_tools.c
 * because it needs to call mcp_checkpoint_groups_reset() from libmcp.a,
 * and test_mcp_transport doesn't link libmcp.a. */

/* Get the last checkpoint number created */
int test_checkpoint_get_last_num(void)
{
    return test_checkpoint_last_num;
}

/* Check if last checkpoint has a condition set */
/* Flags of the most recently added checkpoint */
int test_checkpoint_last_stop(void)
{
    int idx = test_checkpoint_last_num - 1;
    return (idx >= 0 && idx < MAX_TEST_CHECKPOINTS) ? test_checkpoints[idx].stop : -1;
}

/* Operation bits of the most recently added checkpoint: 1 load, 2 store, 4 exec */
int test_checkpoint_last_ops(void)
{
    int idx = test_checkpoint_last_num - 1;
    if (idx < 0 || idx >= MAX_TEST_CHECKPOINTS) {
        return -1;
    }
    return (test_checkpoints[idx].check_load ? 1 : 0)
         | (test_checkpoints[idx].check_store ? 2 : 0)
         | (test_checkpoints[idx].check_exec ? 4 : 0);
}

int test_checkpoint_has_condition(void)
{
    return test_checkpoint_last_has_condition;
}

/* The condition most recently set on a checkpoint (a cond_node_t*), or NULL */
const void *test_checkpoint_last_condition(void)
{
    return test_checkpoint_last_condition_node;
}

/* Phase 2.1: Checkpoint/Breakpoint stubs */
int mon_breakpoint_add_checkpoint(unsigned int start, unsigned int end, int stop, int operation, int temporary, int do_print)
{
    (void)do_print;
    /* Return incrementing checkpoint number for testing */
    test_checkpoint_last_num = ++test_checkpoint_counter;
    test_checkpoint_last_has_condition = 0;  /* Reset condition flag for new checkpoint */
    test_checkpoint_last_condition_node = NULL;

    /* Store checkpoint in our test array */
    if (test_checkpoint_last_num > 0 && test_checkpoint_last_num <= MAX_TEST_CHECKPOINTS) {
        int idx = test_checkpoint_last_num - 1;
        test_checkpoints[idx].checknum = test_checkpoint_last_num;
        test_checkpoints[idx].start_addr = start;
        test_checkpoints[idx].end_addr = end;
        test_checkpoints[idx].stop = stop;
        test_checkpoints[idx].check_exec = (operation & 4) != 0;  /* e_exec */
        test_checkpoints[idx].check_load = (operation & 1) != 0;  /* e_load */
        test_checkpoints[idx].check_store = (operation & 2) != 0; /* e_store */
        test_checkpoints[idx].temporary = temporary;
        test_checkpoints[idx].enabled = 1;  /* Default enabled */
        test_checkpoints[idx].condition = NULL;
        test_checkpoints[idx].hit_count = 0;
    }

    return test_checkpoint_last_num;
}

/* Count a hit of checkpoint `id`, as the monitor does */
void test_checkpoint_hit(int id)
{
    if (id > 0 && id <= MAX_TEST_CHECKPOINTS && test_checkpoints[id - 1].checknum == id) {
        test_checkpoints[id - 1].hit_count++;
    }
}

void mon_breakpoint_delete_checkpoint(unsigned int id)
{
    /* Mark checkpoint as deleted by setting checknum to 0 */
    if (id > 0 && id <= MAX_TEST_CHECKPOINTS) {
        test_checkpoints[id - 1].checknum = 0;
    }
}

void *mon_breakpoint_find_checkpoint(unsigned int id)
{
    /* Return pointer to our test checkpoint structure */
    if (id > 0 && id <= (unsigned int)test_checkpoint_counter) {
        int idx = id - 1;
        if (test_checkpoints[idx].checknum == (int)id) {
            return &test_checkpoints[idx];
        }
    }
    return NULL;
}

/* Like VICE: a lib_malloc'd array of the live checkpoints; caller frees it. */
void *mon_breakpoint_checkpoint_list_get(unsigned int *len)
{
    test_checkpoint_t **list;
    unsigned int n = 0;
    int i;

    list = malloc(sizeof(*list) * MAX_TEST_CHECKPOINTS);
    for (i = 0; list != NULL && i < MAX_TEST_CHECKPOINTS; i++) {
        if (test_checkpoints[i].checknum != 0) {
            list[n++] = &test_checkpoints[i];
        }
    }
    *len = n;
    return list;
}

void mon_breakpoint_switch_checkpoint(int op, unsigned int id)
{
    /* op=1 for enable, op=2 for disable */
    if (id > 0 && id <= MAX_TEST_CHECKPOINTS) {
        int idx = id - 1;
        if (test_checkpoints[idx].checknum == (int)id) {
            test_checkpoints[idx].enabled = (op == 1) ? 1 : 0;
        }
    }
}

void mon_breakpoint_set_ignore_count(unsigned int id, unsigned int count)
{
    (void)id;
    (void)count;
}

void mon_breakpoint_set_checkpoint_quiet(int brk_num, int quiet)
{
    (void)brk_num;
    (void)quiet;
}

void mon_breakpoint_set_checkpoint_condition(int brk_num, void *cnode)
{
    (void)brk_num;
    /* Track that a condition was set, and keep it for the tests to inspect */
    if (cnode != NULL) {
        test_checkpoint_last_has_condition = 1;
    }
    test_checkpoint_last_condition_node = cnode;
    if (brk_num > 0 && brk_num <= MAX_TEST_CHECKPOINTS) {
        test_checkpoints[brk_num - 1].condition = cnode;
    }
}

/* Autostart stubs */
int autostart_autodetect(const char *file_name, const char *program_name,
                         unsigned int program_number, unsigned int runmode)
{
    (void)file_name;
    (void)program_name;
    (void)program_number;
    (void)runmode;
    return 0;  /* Success */
}

/* Phase 2: Execution control stubs */
enum {
    exit_mon_no = 0,
    exit_mon_continue = 1,
    exit_mon_change_flow = 2,
    exit_mon_quit_vice = 3
};

int exit_mon = 0;

void monitor_startup_trap(void)
{
    /* Stub: would trigger monitor entry */
}

void mon_instructions_step(int count)
{
    (void)count;
}

void mon_instructions_next(int count)
{
    (void)count;
}

/* Phase 4: Advanced debugging stubs */
const char *mon_disassemble_to_string_ex(int memspace, unsigned int addr,
    unsigned int opc, unsigned int p1, unsigned int p2, unsigned int p3,
    int hex_mode, unsigned *opc_size)
{
    (void)memspace;
    (void)addr;
    (void)opc;
    (void)p1;
    (void)p2;
    (void)p3;
    (void)hex_mode;
    if (opc_size) *opc_size = 1;
    return "NOP";  /* Return simple instruction for testing */
}

uint8_t mon_get_mem_val(int mem, uint16_t addr)
{
    (void)mem;
    (void)addr;
    return 0xEA;  /* NOP opcode */
}

/* Symbol table storage for testing - mimics real VICE behavior of storing pointers */
#define MAX_TEST_SYMBOLS 64
static struct {
    unsigned int addr;
    char *name;  /* Stores pointer directly, like real VICE */
} test_symbol_table[MAX_TEST_SYMBOLS];
static int test_symbol_count = 0;

void test_symbol_table_clear(void)
{
    /* Note: We don't free names - real VICE doesn't either (expects caller to manage) */
    test_symbol_count = 0;
}

int test_symbol_table_get_count(void)
{
    return test_symbol_count;
}

/* Get stored symbol by index - returns name pointer that was passed in */
const char *test_symbol_table_get_name(int index)
{
    if (index < 0 || index >= test_symbol_count) return NULL;
    return test_symbol_table[index].name;
}

unsigned int test_symbol_table_get_addr(int index)
{
    if (index < 0 || index >= test_symbol_count) return 0;
    return test_symbol_table[index].addr;
}

char *mon_symbol_table_lookup_name(int mem, uint16_t addr)
{
    int i;
    (void)mem;
    /* Search the test symbol table for matching address */
    for (i = 0; i < test_symbol_count; i++) {
        if (test_symbol_table[i].addr == addr) {
            return test_symbol_table[i].name;
        }
    }
    return NULL;  /* No symbol */
}

int mon_symbol_table_lookup_addr(int mem, char *name)
{
    int i;
    (void)mem;
    /* Search the test symbol table for matching name */
    for (i = 0; i < test_symbol_count; i++) {
        if (test_symbol_table[i].name != NULL &&
            strcmp(test_symbol_table[i].name, name) == 0) {
            return (int)test_symbol_table[i].addr;
        }
    }
    return -1;  /* Not found */
}

void mon_add_name_to_symbol_table(unsigned int addr, char *name)
{
    /* Store pointer directly like real VICE does - this exposes use-after-free bugs */
    if (test_symbol_count < MAX_TEST_SYMBOLS) {
        test_symbol_table[test_symbol_count].addr = addr;
        test_symbol_table[test_symbol_count].name = name;  /* Store pointer, don't copy */
        test_symbol_count++;
    }
}

/* Machine control stubs */
void machine_trigger_reset(unsigned int reset_mode)
{
    (void)reset_mode;
}

void machine_set_restore_key(int value)
{
    (void)value;
}

/* Keyboard matrix stubs. The state is kept per position, as the guest's
 * matrix scan would see it, so a test can tell a key that is down from one
 * that was pressed and released. */
static int test_keyarr_presses = 0;
static int test_keyarr_state[8][8];

void keyboard_set_keyarr(int row, int col, int value)
{
    if (row >= 0 && row < 8 && col >= 0 && col < 8) {
        test_keyarr_state[row][col] = value ? 1 : 0;
    }
    if (value) {
        test_keyarr_presses++;
    }
}

int test_keyboard_keyarr_presses(void)
{
    return test_keyarr_presses;
}

/* Test helper: is the matrix key at row/col down? */
int test_keyboard_keyarr_down(int row, int col)
{
    if (row < 0 || row >= 8 || col < 0 || col >= 8) {
        return 0;
    }
    return test_keyarr_state[row][col];
}

/* Test helper: back to a machine that has seen no input and no frames */
void test_input_state_reset(void)
{
    memset(test_keyarr_state, 0, sizeof(test_keyarr_state));
    test_keyarr_presses = 0;
    test_key_presses = 0;
    test_key_releases = 0;
    test_joystick_value[0] = 0;
    test_joystick_value[1] = 0;
}

/* Alarm system stubs. alarm_set() is inline in alarm.h and works on the
 * real structures, so the context here is a real one; the tests read the
 * pending clock from it and dispatch the alarm by hand. */
#include "alarm.h"

CLOCK maincpu_clk = 0;
static alarm_context_t test_alarm_context;
alarm_context_t *maincpu_alarm_context = &test_alarm_context;
static alarm_t *test_alarm_last = NULL;
static int test_alarm_new_calls = 0;

alarm_t *alarm_new(alarm_context_t *context, const char *name,
                   alarm_callback_t callback, void *data)
{
    alarm_t *alarm = calloc(1, sizeof(*alarm));

    (void)name;
    if (alarm == NULL) {
        return NULL;
    }
    if (context->num_pending_alarms == 0) {
        context->next_pending_alarm_clk = CLOCK_MAX;
    }
    alarm->context = context;
    alarm->callback = callback;
    alarm->data = data;
    alarm->pending_idx = -1;
    test_alarm_last = alarm;
    test_alarm_new_calls++;
    return alarm;
}

/* As alarm.c: drop the alarm from the pending list */
void alarm_unset(alarm_t *alarm)
{
    alarm_context_t *context = alarm->context;
    int idx = alarm->pending_idx;
    unsigned int last;

    if (idx < 0) {
        return;
    }
    last = --context->num_pending_alarms;
    if ((unsigned int)idx != last) {
        context->pending_alarms[idx] = context->pending_alarms[last];
        context->pending_alarms[idx].alarm->pending_idx = idx;
    }
    alarm->pending_idx = -1;
    alarm_context_update_next_pending(context);
}

void alarm_log_too_many_alarms(void)
{
    /* Stub - should never be called in tests */
}

/* Test helper: how many alarms have been created */
int test_alarm_new_count(void)
{
    return test_alarm_new_calls;
}

/* Test helper: drop whatever the last alarm created had pending */
void test_alarm_reset(void)
{
    if (test_alarm_last != NULL) {
        alarm_unset(test_alarm_last);
    }
}

/* Test helper: whether the last alarm created is pending */
int test_alarm_pending(void)
{
    return test_alarm_last != NULL && test_alarm_last->pending_idx >= 0;
}

/* Test helper: the clock the last alarm created is pending for */
CLOCK test_alarm_clk(void)
{
    if (!test_alarm_pending()) {
        return 0;
    }
    return test_alarm_context.pending_alarms[test_alarm_last->pending_idx].clk;
}

/* Test helper: the CPU reaches the alarm's clock; dispatch it as the CPU
 * loop does, if it is pending. Returns 1 if it was dispatched. */
int test_alarm_fire(void)
{
    if (!test_alarm_pending()) {
        return 0;
    }
    maincpu_clk = test_alarm_clk();
    test_alarm_last->callback(0, test_alarm_last->data);
    return 1;
}

/* D3: Trap-based dispatch stubs */
#include <stdbool.h>

/* The unit tests call mcp_tools_dispatch() directly, so nothing here
 * depends on the transport's monitor check; default to "not inside the
 * monitor", which is what a running machine reports. Tests that need the
 * monitor open switch it. */
static int test_inside_monitor = 0;

void test_monitor_inside_set(int inside)
{
    test_inside_monitor = inside;
}

bool monitor_is_inside_monitor(void)
{
    return test_inside_monitor ? true : false;
}

/* Traps a test has asked to hold back, as a machine that has not reached
 * the next instruction boundary yet would */
#define TEST_TRAPS_MAX 8
static int test_traps_deferred = 0;
static int test_trap_count = 0;
static void (*test_trap_funcs[TEST_TRAPS_MAX])(uint16_t, void *data);
static void *test_trap_data[TEST_TRAPS_MAX];

void interrupt_maincpu_trigger_trap(void (*trap_func)(uint16_t, void *data), void *data)
{
    if (trap_func == NULL) {
        return;
    }
    if (test_traps_deferred && test_trap_count < TEST_TRAPS_MAX) {
        test_trap_funcs[test_trap_count] = trap_func;
        test_trap_data[test_trap_count] = data;
        test_trap_count++;
        return;
    }
    /* For tests, execute the trap handler immediately (simulates main thread)
     * This makes the trap-based dispatch work in test environment */
    trap_func(0, data);
}

/* Test helper: hold traps back from now on (1), or run them at once (0) */
void test_traps_defer(int defer)
{
    test_traps_deferred = defer;
}

/* Test helper: the machine reaches the next instruction boundary; run the
 * traps held back, in order. Returns how many ran. */
int test_traps_run(void)
{
    int i, n = test_trap_count;

    test_trap_count = 0;
    for (i = 0; i < n; i++) {
        test_trap_funcs[i](0, test_trap_data[i]);
    }
    return n;
}

/* Snapshot stubs for testing */
static char test_snapshot_last_saved[256] = "";
static char test_snapshot_last_loaded[256] = "";
static int test_snapshot_save_result = 0;
static int test_snapshot_load_result = 0;
/* When set, a successful save writes this text to the file, as VICE would */
static const char *test_snapshot_write_text = NULL;

int machine_write_snapshot(const char *name, int save_roms, int save_disks, int event_mode)
{
    (void)save_roms;
    (void)save_disks;
    (void)event_mode;
    if (name) {
        strncpy(test_snapshot_last_saved, name, sizeof(test_snapshot_last_saved) - 1);
        test_snapshot_last_saved[sizeof(test_snapshot_last_saved) - 1] = '\0';
    }
    if (name && test_snapshot_save_result == 0 && test_snapshot_write_text != NULL) {
        FILE *f = fopen(name, "w");
        if (f != NULL) {
            fputs(test_snapshot_write_text, f);
            fclose(f);
        }
    }
    return test_snapshot_save_result;
}

int machine_read_snapshot(const char *name, int event_mode)
{
    (void)event_mode;
    if (name) {
        strncpy(test_snapshot_last_loaded, name, sizeof(test_snapshot_last_loaded) - 1);
        test_snapshot_last_loaded[sizeof(test_snapshot_last_loaded) - 1] = '\0';
    }
    return test_snapshot_load_result;
}

/* Test helpers for snapshot stubs */
const char *test_snapshot_get_last_saved(void) { return test_snapshot_last_saved; }
const char *test_snapshot_get_last_loaded(void) { return test_snapshot_last_loaded; }
void test_snapshot_set_save_result(int result) { test_snapshot_save_result = result; }
void test_snapshot_set_load_result(int result) { test_snapshot_load_result = result; }
void test_snapshot_set_write_text(const char *text) { test_snapshot_write_text = text; }
void test_snapshot_reset(void) {
    test_snapshot_last_saved[0] = '\0';
    test_snapshot_last_loaded[0] = '\0';
    test_snapshot_save_result = 0;
    test_snapshot_load_result = 0;
    test_snapshot_write_text = NULL;
}

/* archdep stub for config path */
const char *archdep_user_config_path(void)
{
    return "/tmp/vice-test-config";
}

/* archdep_mkdir stub - just succeeds */
int archdep_mkdir(const char *pathname, int mode)
{
    (void)pathname;
    (void)mode;
    return 0;  /* Success */
}

void *archdep_opendir(const char *path, int mode)
{
    (void)mode;
    return opendir(path);
}

const char *archdep_readdir(void *dir)
{
    struct dirent *entry;

    if (dir == NULL) {
        return NULL;
    }

    entry = readdir((DIR *)dir);
    if (entry == NULL) {
        return NULL;
    }

    return entry->d_name;
}

void archdep_closedir(void *dir)
{
    if (dir != NULL) {
        closedir((DIR *)dir);
    }
}

char *archdep_tmpnam(void)
{
    return lib_strdup("/tmp/vice-mcp-test-screenshot");
}

/* util_join_paths stub - simple concatenation for testing */
char *util_join_paths(const char *path, ...)
{
    va_list args;
    const char *component;
    size_t total_len = 0;
    char *result;
    char *p;

    /* Calculate total length needed */
    total_len = strlen(path);
    va_start(args, path);
    while ((component = va_arg(args, const char *)) != NULL) {
        total_len += 1 + strlen(component);  /* +1 for '/' */
    }
    va_end(args);

    /* Allocate and build result */
    result = lib_malloc(total_len + 1);
    if (result == NULL) {
        return NULL;
    }
    strcpy(result, path);
    p = result + strlen(result);

    va_start(args, path);
    while ((component = va_arg(args, const char *)) != NULL) {
        *p++ = '/';
        strcpy(p, component);
        p += strlen(component);
    }
    va_end(args);

    return result;
}

/* =============================================================================
 * Memory search test support
 *
 * Provides a configurable memory buffer that mem_read() and mem_bank_peek()
 * can use to simulate specific memory patterns for testing memory.search.
 * The static variables are declared above near mem_read().
 * ============================================================================= */

/* Initialize test memory buffer with default pattern */
static void test_memory_init(void)
{
    int i;
    for (i = 0; i < 65536; i++) {
        test_memory_buffer[i] = (uint8_t)(i & 0xFF);  /* Simple pattern */
    }
    test_memory_buffer_initialized = 1;
}

/* Write bytes to test memory at specified address - available to tests */
void test_memory_set(uint16_t addr, const uint8_t *data, size_t len)
{
    size_t i;
    if (!test_memory_buffer_initialized) {
        test_memory_init();
    }
    for (i = 0; i < len && (addr + i) < 65536; i++) {
        test_memory_buffer[addr + i] = data[i];
    }
}

/* Write a single byte to test memory */
void test_memory_set_byte(uint16_t addr, uint8_t value)
{
    if (!test_memory_buffer_initialized) {
        test_memory_init();
    }
    test_memory_buffer[addr] = value;
}

void test_io_set_byte(uint16_t addr, uint8_t value)
{
    if (!test_io_memory_enabled) {
        memset(test_io_memory_buffer, 0, sizeof(test_io_memory_buffer));
        test_io_memory_enabled = 1;
    }
    test_io_memory_buffer[addr - 0xD000] = value;
}

uint8_t test_io_get_byte(uint16_t addr)
{
    return test_io_memory_buffer[addr - 0xD000];
}

/* Clear test memory to all zeros */
void test_memory_clear(void)
{
    memset(test_memory_buffer, 0, sizeof(test_memory_buffer));
    test_memory_buffer_initialized = 1;
    test_io_memory_enabled = 0;
}

/* Get a single byte from test memory */
uint8_t test_memory_get_byte(uint16_t addr)
{
    if (!test_memory_buffer_initialized) {
        test_memory_init();
    }
    return test_memory_buffer[addr];
}

/* =============================================================================
 * Cycles stopwatch test support
 *
 * Simulates the monitor stopwatch functionality for testing the
 * vice.cycles.stopwatch tool without requiring the full VICE runtime.
 * ============================================================================= */

/* Simulated stopwatch state */
static unsigned long test_stopwatch_start = 0;
static unsigned long test_stopwatch_current_clock = 0;

/* Reset test stopwatch to initial state */
void test_stopwatch_reset(void)
{
    test_stopwatch_start = 0;
    test_stopwatch_current_clock = 0;
}

/* Set the elapsed cycles for testing */
void test_stopwatch_set_cycles(unsigned long cycles)
{
    /* Set current clock so that elapsed = cycles */
    test_stopwatch_current_clock = test_stopwatch_start + cycles;
}

/* Get the current elapsed cycles */
unsigned long test_stopwatch_get_cycles(void)
{
    return test_stopwatch_current_clock - test_stopwatch_start;
}

/* Monitor stopwatch stubs - called by the actual tool implementation */
void mon_stopwatch_reset(void)
{
    /* Reset: set start to current clock, so elapsed becomes 0 */
    test_stopwatch_start = test_stopwatch_current_clock;
}

unsigned long mon_stopwatch_get_elapsed(void)
{
    return test_stopwatch_current_clock - test_stopwatch_start;
}

/* =============================================================================
 * Snapshot Memory Test Support
 *
 * Provides test support for the vice.memory.compare snapshot mode.
 * Allows tests to create mock VSF (VICE Snapshot Format) files with
 * specific memory contents for comparing against live memory.
 * ============================================================================= */

/* Storage for mock snapshot memory - 64KB for C64 memory */
static uint8_t test_snapshot_memory[65536];
static int test_snapshot_memory_valid = 0;

/* Set snapshot memory contents for testing */
void test_snapshot_memory_set(uint16_t addr, const uint8_t *data, size_t len)
{
    size_t i;
    for (i = 0; i < len && (addr + i) < 65536; i++) {
        test_snapshot_memory[addr + i] = data[i];
    }
    test_snapshot_memory_valid = 1;
}

/* Set a single byte in snapshot memory */
void test_snapshot_memory_set_byte(uint16_t addr, uint8_t value)
{
    test_snapshot_memory[addr] = value;
    test_snapshot_memory_valid = 1;
}

/* Clear snapshot memory to all zeros */
void test_snapshot_memory_clear(void)
{
    memset(test_snapshot_memory, 0, sizeof(test_snapshot_memory));
    test_snapshot_memory_valid = 1;
}

/* Get a single byte from snapshot memory */
uint8_t test_snapshot_memory_get_byte(uint16_t addr)
{
    return test_snapshot_memory[addr];
}

/* Invalidate snapshot memory (simulate file not found) */
void test_snapshot_memory_invalidate(void)
{
    test_snapshot_memory_valid = 0;
}

/* Check if snapshot memory is valid */
int test_snapshot_memory_is_valid(void)
{
    return test_snapshot_memory_valid;
}

/* Create a mock VSF file at the given path with the current test_snapshot_memory contents.
 * This creates a minimal valid VSF file structure that the real parser can read.
 *
 * VSF format:
 *   - Magic: "VICE Snapshot File\032" (19 bytes)
 *   - Version: major (1), minor (1)
 *   - Machine name: "C64" padded to 16 bytes
 *   - VICE version magic: "VICE Version\032" (13 bytes)
 *   - VICE version: 4 bytes + revision 4 bytes
 *   - C64MEM module:
 *     - Name: "C64MEM" padded to 16 bytes
 *     - Major/minor version: 2 bytes
 *     - Size: 4 bytes (little-endian, includes header = 22 + data size)
 *     - pport.data, pport.dir, exrom, game: 4 bytes
 *     - RAM: 65536 bytes
 *     - More port state data (14 bytes for version 0.1)
 *
 * Returns 0 on success, -1 on failure.
 */
int test_create_mock_vsf(const char *path)
{
    FILE *f;
    static const char magic[] = "VICE Snapshot File\032";
    static const char version_magic[] = "VICE Version\032";
    static const char machine_name[16] = "C64\0\0\0\0\0\0\0\0\0\0\0\0\0";
    static const char module_name[16] = "C64MEM\0\0\0\0\0\0\0\0\0\0";
    uint8_t header[4] = {0, 0, 0, 0};  /* pport.data, pport.dir, exrom, game */
    uint8_t port_state[14] = {0};  /* Additional port state for v0.1 */
    uint32_t module_size;
    uint8_t size_bytes[4];

    f = fopen(path, "wb");
    if (f == NULL) {
        return -1;
    }

    /* Write file header */
    fwrite(magic, 1, 19, f);  /* Magic string */
    fputc(1, f); fputc(0, f);  /* Version 1.0 */
    fwrite(machine_name, 1, 16, f);  /* Machine name */

    /* Write VICE version info */
    fwrite(version_magic, 1, 13, f);
    fputc(3, f); fputc(9, f); fputc(0, f); fputc(0, f);  /* VICE 3.9.0.0 */
    fputc(0, f); fputc(0, f); fputc(0, f); fputc(0, f);  /* Revision 0 */

    /* Write C64MEM module */
    fwrite(module_name, 1, 16, f);  /* Module name */
    fputc(0, f);  /* Major version 0 */
    fputc(1, f);  /* Minor version 1 */

    /* Module size: header(22) + pport(4) + RAM(65536) + port_state(14) */
    module_size = 22 + 4 + 65536 + 14;
    size_bytes[0] = module_size & 0xFF;
    size_bytes[1] = (module_size >> 8) & 0xFF;
    size_bytes[2] = (module_size >> 16) & 0xFF;
    size_bytes[3] = (module_size >> 24) & 0xFF;
    fwrite(size_bytes, 1, 4, f);

    /* Module data */
    fwrite(header, 1, 4, f);  /* pport.data, pport.dir, exrom, game */
    fwrite(test_snapshot_memory, 1, 65536, f);  /* RAM */
    fwrite(port_state, 1, 14, f);  /* Additional port state */

    fclose(f);
    return 0;
}

/* =============================================================================
 * UI Pause API stubs
 *
 * Simulates the UI pause functionality for testing execution control tools.
 * ============================================================================= */

static int test_ui_pause_state = 0;

int ui_pause_active(void)
{
    return test_ui_pause_state;
}

void ui_pause_enable(void)
{
    test_ui_pause_state = 1;
}

static int test_ui_pause_disables = 0;

void ui_pause_disable(void)
{
    test_ui_pause_state = 0;
    test_ui_pause_disables++;
}

/* Test helper: how many times the pause flag has been dropped */
int test_ui_pause_disable_count(void)
{
    return test_ui_pause_disables;
}

/* mcp_hold_paused() lives in monitor.c. Like the real one it takes a
 * pending pause and raises the pause flag; in tests the hold then returns
 * at once, leaving the machine held. */
static unsigned int test_mcp_stops = 0;

void mcp_hold_paused(void)
{
    test_mcp_stops++;
    test_mcp_pause_pending = 0;
    test_ui_pause_state = 1;
}

/* mcp_stop_count() lives in monitor.c: holds and resets so far */
unsigned int mcp_stop_count(void)
{
    return test_mcp_stops;
}

/* mcp_cancel_step() lives in monitor.c; here it drops the step flag, as
 * the real one does with the rest of the step, and counts the call */
static int test_step_cancels = 0;

void mcp_cancel_step(void)
{
    test_mcp_step_active = 0;
    test_step_cancels++;
}

/* Test helper: how many times a step has been dropped */
int test_step_cancel_count(void)
{
    return test_step_cancels;
}

/* Test helper to reset UI pause state */
void test_ui_pause_reset(void)
{
    test_ui_pause_state = 0;
}

/* Test helper to set UI pause state directly */
void test_ui_pause_set(int paused)
{
    test_ui_pause_state = paused;
}

/* =============================================================================
 * Machine class and resource stubs for machine config testing
 * ============================================================================= */

/* Machine class bit flags (matching machine.h values) */
#define VICE_MACHINE_NONE       0
#define VICE_MACHINE_C64        (1U<<0)
#define VICE_MACHINE_C128       (1U<<1)
#define VICE_MACHINE_VIC20      (1U<<2)
#define VICE_MACHINE_PET        (1U<<3)
#define VICE_MACHINE_CBM5x0     (1U<<4)
#define VICE_MACHINE_CBM6x0     (1U<<5)
#define VICE_MACHINE_PLUS4      (1U<<6)
#define VICE_MACHINE_C64DTV     (1U<<7)
#define VICE_MACHINE_C64SC      (1U<<8)
#define VICE_MACHINE_VSID       (1U<<9)
#define VICE_MACHINE_SCPU64     (1U<<10)

int machine_class = 1;  /* Default: VICE_MACHINE_C64 */

void test_set_machine_class(int mc) {
    machine_class = mc;
}

/* Simple key-value resource system for testing */
#define MAX_TEST_RESOURCES 32
static struct { char name[64]; int value; } test_resources[MAX_TEST_RESOURCES];
/* One (name, value) pair resources_set_int refuses, like a real resource
 * rejecting an out-of-range value. */
static char test_reject_name[64] = "";
static int test_reject_value = 0;

void test_resources_reject(const char *name, int value)
{
    snprintf(test_reject_name, sizeof(test_reject_name), "%s", name ? name : "");
    test_reject_value = value;
}
static int test_resource_count = 0;

int resources_get_int(const char *name, int *value_return) {
    int i;
    for (i = 0; i < test_resource_count; i++) {
        if (strcmp(test_resources[i].name, name) == 0) {
            *value_return = test_resources[i].value;
            return 0;
        }
    }
    return -1;  /* Not found */
}

int resources_set_int(const char *name, int value) {
    int i;
    if (test_reject_name[0] != '\0' && strcmp(name, test_reject_name) == 0
        && value == test_reject_value) {
        return -1;
    }
    /* Update existing */
    for (i = 0; i < test_resource_count; i++) {
        if (strcmp(test_resources[i].name, name) == 0) {
            test_resources[i].value = value;
            return 0;
        }
    }
    /* Add new */
    if (test_resource_count < MAX_TEST_RESOURCES) {
        snprintf(test_resources[test_resource_count].name,
                 sizeof(test_resources[test_resource_count].name), "%s", name);
        test_resources[test_resource_count].value = value;
        test_resource_count++;
        return 0;
    }
    return -1;
}

/* Every test resource is an integer; names match ignoring case, as in VICE.
 * Returns resource_type_t: RES_INTEGER (0), or -1 for an unknown name. */
int resources_query_type(const char *name) {
    int i;
    for (i = 0; i < test_resource_count; i++) {
        if (strcasecmp(test_resources[i].name, name) == 0) {
            return 0;
        }
    }
    return -1;
}

void test_resources_reset(void) {
    test_resource_count = 0;
    stub_warp_mode = 0;
    test_reject_name[0] = '\0';
}

void test_resources_set(const char *name, int value) {
    resources_set_int(name, value);
}

void test_setup_c64_defaults(void) {
    machine_class = 1;  /* VICE_MACHINE_C64 */
    test_resources_reset();
    test_resources_set("MachineVideoStandard", 2);
    test_resources_set("Speed", 100);
    test_resources_set("SidModel", 1);
    test_resources_set("CIA1Model", 1);
    test_resources_set("CIA2Model", 1);
}

/* Stubs needed by mcp_server.o (loaded via force_load) */
int cmdline_register_options(void *options) {
    (void)options;
    return 0;
}

int resources_register_int(void *resources) {
    (void)resources;
    return 0;
}

int resources_register_string(void *resources) {
    (void)resources;
    return 0;
}

int resources_set_string(const char *name, const char *value) {
    (void)name;
    (void)value;
    return 0;
}

/* lib_calloc and lib_realloc stubs (needed by mcp_transport.o via force_load) */
void *lib_calloc(size_t nmemb, size_t size)
{
    return calloc(nmemb, size);
}

void *lib_realloc(void *ptr, size_t size)
{
    return realloc(ptr, size);
}

/* archdep_tick.h: the step tool polls for the hold with these, against
 * the clock. The sleep is real, so that a test can stop the machine from
 * another thread while the tool waits, and a step that nothing stops runs
 * out its budget. */
typedef uint32_t tick_t;

tick_t tick_per_second(void)
{
    return 1000000;
}

tick_t tick_now(void)
{
    struct timespec now;

    clock_gettime(CLOCK_MONOTONIC, &now);
    return (tick_t)((uint64_t)now.tv_sec * 1000000u + (uint64_t)now.tv_nsec / 1000u);
}

tick_t tick_now_delta(tick_t previous_tick)
{
    return tick_now() - previous_tick;
}

void tick_sleep(tick_t delay)
{
    struct timespec ts;

    ts.tv_sec = (time_t)(delay / 1000000);
    ts.tv_nsec = (long)(delay % 1000000) * 1000L;
    nanosleep(&ts, NULL);
}

/* Mainlock stubs (needed by mcp_transport.o via force_load) */
void mainlock_obtain(void)
{
    /* No-op in test environment */
}

void mainlock_release(void)
{
    /* No-op in test environment */
}
