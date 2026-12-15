/* Optional shim for the Samsung UI's existing rotary-position polling. */
#define _DEFAULT_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <sys/syscall.h>
#include <unistd.h>

static int (*driver_ioctl)(int, unsigned long, ...);
static ssize_t (*real_write)(int, const void *, size_t);
static int handset_ui;
static int marked;
static int led_state = -1;
static const char control[] = "/var/tmp/smt-ui-jog";
static const int *boot_lcd;
static unsigned char stock_logo[1024], custom_logo[1024];

static const unsigned char glyphs[][7] = {
    {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30}, {14,17,16,16,16,17,14},
    {30,17,17,17,17,17,30}, {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17}, {14,4,4,4,4,4,14},
    {7,2,2,2,18,18,12}, {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17}, {14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16}, {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4}, {17,17,17,17,17,17,14},
    {17,17,17,17,17,10,4}, {17,17,17,21,21,21,10}, {17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31},
    {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31},
    {30,1,1,14,1,1,30}, {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8}, {14,17,17,14,17,17,14},
    {14,17,17,15,1,1,14}, {0,0,0,31,0,0,0}, {0,0,0,0,0,0,0}
};

static int glyph_index(unsigned char ch)
{
    if (ch >= 'a' && ch <= 'z') ch -= 'a' - 'A';
    if (ch >= 'A' && ch <= 'Z') return ch - 'A';
    if (ch >= '0' && ch <= '9') return 26 + ch - '0';
    if (ch == '-') return 36;
    return ch == ' ' ? 37 : -1;
}

static void lcd_pixel(unsigned char *frame, unsigned x, unsigned y)
{
    frame[x * 8 + 7 - y / 8] |= 1U << (y % 8);
}

static int render_boot_text(const char *text, unsigned length, unsigned char *frame)
{
    if (!length || length > 10) return 0;
    memset(frame, 0, 1024);
    unsigned scale = length <= 7 ? 3 : 2;
    unsigned left = (128 - (6 * length - 1) * scale) / 2;
    unsigned top = (64 - 7 * scale) / 2;
    for (unsigned i = 0; i < length; ++i) {
        int glyph = glyph_index((unsigned char)text[i]);
        if (glyph < 0) return 0;
        for (unsigned y = 0; y < 7; ++y) {
            for (unsigned x = 0; x < 5; ++x) {
                if (!(glyphs[glyph][y] & (16U >> x))) continue;
                /* boot_image rows run bottom-up on the panel, as the stock
                 * logo shows: draw the caption the same way, or it appears
                 * upside down. */
                for (unsigned dy = 0; dy < scale; ++dy)
                    for (unsigned dx = 0; dx < scale; ++dx)
                        lcd_pixel(frame, left + (6 * i + x) * scale + dx, 63 - (top + y * scale + dy));
            }
        }
    }
    return 1;
}

static void prepare_boot_logo(void)
{
    char text[12];
    int config = open("/configs/smt-admin-web/boot-caption", O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
    if (config < 0) return;
    struct stat identity;
    ssize_t size = 0;
    if (!fstat(config, &identity) && S_ISREG(identity.st_mode) && identity.st_size < (off_t)sizeof(text))
        size = read(config, text, sizeof(text));
    close(config);
    if (size <= 0 || size >= (ssize_t)sizeof(text)) return;
    if (text[size - 1] == '\n') --size;
    if (!render_boot_text(text, (unsigned)size, custom_logo)) return;

    /* The Samsung UI exports its 128x64 row-major bitmap and the LCD descriptor. */
    const uint32_t *bitmap = dlsym(RTLD_DEFAULT, "boot_image");
    const int *lcd = dlsym(RTLD_DEFAULT, "fd_lcd0");
    if (!bitmap || !lcd) return;
    for (unsigned y = 0; y < 64; ++y)
        for (unsigned x = 0; x < 128; ++x)
            if (bitmap[4 * y + x / 32] & (UINT32_C(0x80000000) >> (x % 32)))
                lcd_pixel(stock_logo, x, y);
    boot_lcd = lcd;
}

ssize_t write(int fd, const void *data, size_t size)
{
    if (!real_write) real_write = dlsym(RTLD_NEXT, "write");
    if (boot_lcd && data && fd == *boot_lcd && size == sizeof(stock_logo) &&
        !memcmp(data, stock_logo, size))
        data = custom_logo;
    if (real_write) return real_write(fd, data, size);
    return syscall(SYS_write, fd, data, size);
}

__attribute__((constructor)) static void identify_ui(void)
{
    char name[96];
    ssize_t size = readlink("/proc/self/exe", name, sizeof(name) - 1);
    if (size <= 0) return;
    name[size] = 0;
    handset_ui = !strcmp(name, "/var/ggsvca_ipp") || !strcmp(name, "/sbin/ggsvca_ipp");
    if (handset_ui) {
        prepare_boot_logo();
        const char *preload = getenv("LD_PRELOAD");
        if (preload && !strcmp(preload, "/usr/share/smt-remote/smt-ui.so"))
            unsetenv("LD_PRELOAD");
        led_state = open("/var/tmp/smt-ui-led", O_RDWR | O_CREAT | O_TRUNC | O_NOFOLLOW, 0600);
        if (led_state >= 0 && ftruncate(led_state, 128)) {
            close(led_state);
            led_state = -1;
        }
    }
}

static void mark_ready(void)
{
    if (marked) return;
    int fd = open("/var/tmp/smt-ui-ready", O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0600);
    if (fd < 0) return;
    char pid[20];
    int size = snprintf(pid, sizeof(pid), "%ld\n", (long)getpid());
    if (size > 0 && size < (int)sizeof(pid) && write(fd, pid, (size_t)size) == size) marked = 1;
    close(fd);
}

int ioctl(int fd, unsigned long request, ...)
{
    if (!driver_ioctl) driver_ioctl = dlsym(RTLD_NEXT, "ioctl");
    if (!driver_ioctl) return -1;
    va_list arguments;
    va_start(arguments, request);
    unsigned long argument = va_arg(arguments, unsigned long);
    va_end(arguments);
    int actual = driver_ioctl(fd, request, argument);
    if (!handset_ui || (request > 1 && request != 3) || actual < 0) return actual;
    struct stat identity;
    if (fstat(fd, &identity) || !S_ISCHR(identity.st_mode) ||
        major(identity.st_rdev) != 254 || minor(identity.st_rdev) != 0) return actual;
    if (request <= 1) {
        if (led_state >= 0 && argument < 128) {
            unsigned char state = (unsigned char)request;
            pwrite(led_state, &state, 1, (off_t)argument);
        }
        return actual;
    }
    if (actual > 2) return actual;
    mark_ready();
    int state = open(control, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
    if (state < 0) return actual;
    unsigned char position[2];
    ssize_t size = read(state, position, sizeof(position));
    close(state);
    if (size != 2 || position[0] > 2 || position[1] > 2) return actual;
    if (actual == position[1]) return position[0];
    unlink(control);
    return actual;
}
