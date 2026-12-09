// SPDX-License-Identifier: MIT
//
// Hardware: GPIO (character device), I2C, SPI, serial ports, infrared (LIRC),
// battery, backlight, IMU (IIO), CPU temperature and the Grove/HAT power.
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include "zf.h"

#if defined(__linux__)
#include <linux/gpio.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <linux/lirc.h>
#include <linux/spi/spidev.h>
#endif

#define ERR_HW (-2048)
#define ERR_I2C (-2049)

// ---------------------------------------------------------------- GPIO
#define MAXPIN 64
static int gpio_chip = 0;
static int chip_fd = -1;
static int line_fd[MAXPIN];
static int line_mode[MAXPIN];  // 0 none, 1 in, 2 out
static bool gpio_init_done;

static void gpio_init(void) {
    if (gpio_init_done) return;
    for (int i = 0; i < MAXPIN; i++) line_fd[i] = -1;
    gpio_init_done = true;
}

static void release_pin(int pin) {
    if (line_fd[pin] >= 0) close(line_fd[pin]);
    line_fd[pin] = -1;
    line_mode[pin] = 0;
}

static int open_chip(void) {
    if (chip_fd >= 0) return chip_fd;
    char p[64];
    snprintf(p, sizeof p, "/dev/gpiochip%d", gpio_chip);
    chip_fd = open(p, O_RDWR | O_CLOEXEC);
    return chip_fd;
}

static bool request_pin(int pin, uint64_t flags, int init) {
#if defined(GPIO_V2_GET_LINE_IOCTL)
    gpio_init();
    if (pin < 0 || pin >= MAXPIN) {
        vm.throw_code = -24;
        return false;
    }
    if (open_chip() < 0) {
        vm.throw_code = IOR(errno);
        return false;
    }
    release_pin(pin);
    struct gpio_v2_line_request req;
    memset(&req, 0, sizeof req);
    req.offsets[0] = (uint32_t)pin;
    req.num_lines = 1;
    snprintf(req.consumer, sizeof req.consumer, "zeroforth");
    req.config.flags = flags;
    if (flags & GPIO_V2_LINE_FLAG_OUTPUT) {
        req.config.num_attrs = 1;
        req.config.attrs[0].attr.id = GPIO_V2_LINE_ATTR_ID_OUTPUT_VALUES;
        req.config.attrs[0].attr.values = init ? 1 : 0;
        req.config.attrs[0].mask = 1;
    }
    if (ioctl(chip_fd, GPIO_V2_GET_LINE_IOCTL, &req) != 0) {
        vm.throw_code = IOR(errno);
        return false;
    }
    line_fd[pin] = req.fd;
    line_mode[pin] = (flags & GPIO_V2_LINE_FLAG_OUTPUT) ? 2 : 1;
    return true;
#else
    (void)pin;
    (void)flags;
    (void)init;
    vm.throw_code = ERR_HW;
    return false;
#endif
}

static void w_gpio_chip(void) {
    NEED(1);
    cell n = DPOP();
    gpio_init();
    for (int i = 0; i < MAXPIN; i++) release_pin(i);
    if (chip_fd >= 0) close(chip_fd);
    chip_fd = -1;
    gpio_chip = (int)n;
}

#if defined(GPIO_V2_GET_LINE_IOCTL)
#define F_IN GPIO_V2_LINE_FLAG_INPUT
#define F_OUT GPIO_V2_LINE_FLAG_OUTPUT
#define F_PU GPIO_V2_LINE_FLAG_BIAS_PULL_UP
#define F_PD GPIO_V2_LINE_FLAG_BIAS_PULL_DOWN
#else
#define F_IN 1
#define F_OUT 2
#define F_PU 4
#define F_PD 8
#endif

static void w_output(void) {
    NEED(1);
    request_pin((int)DPOP(), F_OUT, 0);
}
static void w_input(void) {
    NEED(1);
    request_pin((int)DPOP(), F_IN, 0);
}
static void w_input_pullup(void) {
    NEED(1);
    request_pin((int)DPOP(), F_IN | F_PU, 0);
}
static void w_input_pulldown(void) {
    NEED(1);
    request_pin((int)DPOP(), F_IN | F_PD, 0);
}

static void set_pin(int pin, int v) {
#if defined(GPIO_V2_GET_LINE_IOCTL)
    gpio_init();
    if (pin < 0 || pin >= MAXPIN) THROW(-24);
    if (line_mode[pin] != 2 && !request_pin(pin, F_OUT, v)) return;
    struct gpio_v2_line_values lv = {.bits = v ? 1 : 0, .mask = 1};
    if (ioctl(line_fd[pin], GPIO_V2_LINE_SET_VALUES_IOCTL, &lv) != 0) THROW(IOR(errno));
#else
    (void)pin;
    (void)v;
    THROW(ERR_HW);
#endif
}

static int get_pin(int pin) {
#if defined(GPIO_V2_GET_LINE_IOCTL)
    gpio_init();
    if (pin < 0 || pin >= MAXPIN) {
        vm.throw_code = -24;
        return 0;
    }
    if (line_mode[pin] == 0 && !request_pin(pin, F_IN, 0)) return 0;
    struct gpio_v2_line_values lv = {.bits = 0, .mask = 1};
    if (ioctl(line_fd[pin], GPIO_V2_LINE_GET_VALUES_IOCTL, &lv) != 0) {
        vm.throw_code = IOR(errno);
        return 0;
    }
    return (int)(lv.bits & 1);
#else
    (void)pin;
    vm.throw_code = ERR_HW;
    return 0;
#endif
}

static void w_high(void) {
    NEED(1);
    set_pin((int)DPOP(), 1);
}
static void w_low(void) {
    NEED(1);
    set_pin((int)DPOP(), 0);
}
static void w_pin_store(void) {
    NEED(2);
    cell pin = DPOP(), f = DPOP();
    set_pin((int)pin, f != 0);
}
static void w_pin_fetch(void) {
    NEED(1);
    int v = get_pin((int)DPOP());
    DPUSH(v ? -1 : 0);
}
static void w_toggle(void) {
    NEED(1);
    int pin = (int)DPOP();
    int v = get_pin(pin);
    if (vm.throw_code) return;
    set_pin(pin, !v);
}
static void w_release_pin(void) {
    NEED(1);
    cell pin = DPOP();
    gpio_init();
    if (pin >= 0 && pin < MAXPIN) release_pin((int)pin);
}

// ---------------------------------------------------------------- I2C
static int i2c_bus = 1;
static int i2c_fd = -1;

static int i2c_open(void) {
    if (i2c_fd >= 0) return i2c_fd;
    char p[32];
    snprintf(p, sizeof p, "/dev/i2c-%d", i2c_bus);
    i2c_fd = open(p, O_RDWR | O_CLOEXEC);
    return i2c_fd;
}

static void w_i2c_bus(void) {
    NEED(1);
    i2c_bus = (int)DPOP();
    if (i2c_fd >= 0) close(i2c_fd);
    i2c_fd = -1;
}

static cell i2c_xfer(int addr, const void *w, size_t wn, void *r, size_t rn) {
#if defined(__linux__)
    if (i2c_open() < 0) return IOR(errno);
    struct i2c_msg msgs[2];
    int n = 0;
    if (wn) {
        msgs[n].addr = (uint16_t)addr;
        msgs[n].flags = 0;
        msgs[n].len = (uint16_t)wn;
        msgs[n].buf = (uint8_t *)w;
        n++;
    }
    if (rn) {
        msgs[n].addr = (uint16_t)addr;
        msgs[n].flags = I2C_M_RD;
        msgs[n].len = (uint16_t)rn;
        msgs[n].buf = (uint8_t *)r;
        n++;
    }
    struct i2c_rdwr_ioctl_data d = {msgs, (uint32_t)n};
    if (ioctl(i2c_fd, I2C_RDWR, &d) < 0) return IOR(errno);
    return 0;
#else
    (void)addr; (void)w; (void)wn; (void)r; (void)rn;
    return ERR_HW;
#endif
}

static void w_i2c_write(void) {
    NEED(3);
    cell addr = DPOP(), u = DPOP();
    void *a = (void *)DPOP();
    DPUSH(i2c_xfer((int)addr, a, (size_t)u, NULL, 0));
}
static void w_i2c_read(void) {
    NEED(3);
    cell addr = DPOP(), u = DPOP();
    void *a = (void *)DPOP();
    DPUSH(i2c_xfer((int)addr, NULL, 0, a, (size_t)u));
}
static void w_i2c_write_read(void) {
    NEED(5);
    cell addr = DPOP(), u2 = DPOP();
    void *a2 = (void *)DPOP();
    cell u1 = DPOP();
    void *a1 = (void *)DPOP();
    DPUSH(i2c_xfer((int)addr, a1, (size_t)u1, a2, (size_t)u2));
}
static void w_i2c_reg_fetch(void) {
    NEED(2);
    cell addr = DPOP(), reg = DPOP();
    uint8_t r = (uint8_t)reg, v = 0;
    cell ior = i2c_xfer((int)addr, &r, 1, &v, 1);
    if (ior) THROW(ior);
    DPUSH(v);
}
static void w_i2c_reg_store(void) {
    NEED(3);
    cell addr = DPOP(), reg = DPOP(), val = DPOP();
    uint8_t b[2] = {(uint8_t)reg, (uint8_t)val};
    cell ior = i2c_xfer((int)addr, b, 2, NULL, 0);
    if (ior) THROW(ior);
}

static int probe(int addr) {
#if defined(__linux__)
    if (i2c_open() < 0) return -1;
    if (ioctl(i2c_fd, I2C_SLAVE, addr) < 0) return errno == EBUSY ? 2 : 0;
    union i2c_smbus_data data;
    struct i2c_smbus_ioctl_data args;
    memset(&args, 0, sizeof args);
    // Like i2cdetect: read for EEPROM-ish ranges, quick write elsewhere.
    if ((addr >= 0x30 && addr <= 0x37) || (addr >= 0x50 && addr <= 0x5F)) {
        args.read_write = I2C_SMBUS_READ;
        args.size = I2C_SMBUS_BYTE;
        args.data = &data;
    } else {
        args.read_write = I2C_SMBUS_WRITE;
        args.size = I2C_SMBUS_QUICK;
        args.data = NULL;
    }
    return ioctl(i2c_fd, I2C_SMBUS, &args) >= 0 ? 1 : 0;
#else
    (void)addr;
    return -1;
#endif
}

static void w_i2c_probe(void) {
    NEED(1);
    int r = probe((int)DS(0));
    DS(0) = r > 0 ? -1 : 0;
}

static void w_i2c_scan(void) {
    if (i2c_open() < 0) THROW(IOR(errno));
    zf_printf("I2C bus %d", i2c_bus);
    zf_cr();
    zf_puts("    0  1  2  3  4  5  6  7  8  9  a  b  c  d  e  f");
    zf_cr();
    for (int row = 0; row < 8; row++) {
        zf_printf("%02x:", row * 16);
        for (int c = 0; c < 16; c++) {
            int a = row * 16 + c;
            if (a < 0x03 || a > 0x77) {
                zf_puts("   ");
                continue;
            }
            int r = probe(a);
            if (r == 1)
                zf_printf(" %02x", a);
            else if (r == 2)
                zf_puts(" UU");
            else
                zf_puts(" --");
        }
        zf_cr();
    }
}

// ---------------------------------------------------------------- SPI
static int spi_fd = -1;
static uint32_t spi_speed = 1000000;
static uint8_t spi_mode;

static void w_spi_open(void) {
    NEED(2);
    cell cs = DPOP(), bus = DPOP();
    if (spi_fd >= 0) close(spi_fd);
    char p[48];
    snprintf(p, sizeof p, "/dev/spidev%ld.%ld", (long)bus, (long)cs);
    spi_fd = open(p, O_RDWR | O_CLOEXEC);
    DPUSH(spi_fd < 0 ? IOR(errno) : 0);
#if defined(__linux__)
    if (spi_fd >= 0) {
        ioctl(spi_fd, SPI_IOC_WR_MODE, &spi_mode);
        ioctl(spi_fd, SPI_IOC_WR_MAX_SPEED_HZ, &spi_speed);
        uint8_t bits = 8;
        ioctl(spi_fd, SPI_IOC_WR_BITS_PER_WORD, &bits);
    }
#endif
}
static void w_spi_mode(void) {
    NEED(1);
    spi_mode = (uint8_t)DPOP();
#if defined(__linux__)
    if (spi_fd >= 0 && ioctl(spi_fd, SPI_IOC_WR_MODE, &spi_mode) < 0) THROW(IOR(errno));
#endif
}
static void w_spi_speed(void) {
    NEED(1);
    spi_speed = (uint32_t)DPOP();
#if defined(__linux__)
    if (spi_fd >= 0 && ioctl(spi_fd, SPI_IOC_WR_MAX_SPEED_HZ, &spi_speed) < 0) THROW(IOR(errno));
#endif
}
static void w_spi_xfer(void) {
    NEED(2);
    cell u = DPOP();
    void *a = (void *)DPOP();
    if (spi_fd < 0) {
        DPUSH(ERR_HW);
        return;
    }
#if defined(__linux__)
    struct spi_ioc_transfer tr;
    memset(&tr, 0, sizeof tr);
    tr.tx_buf = (unsigned long)a;
    tr.rx_buf = (unsigned long)a;
    tr.len = (uint32_t)u;
    tr.speed_hz = spi_speed;
    tr.bits_per_word = 8;
    DPUSH(ioctl(spi_fd, SPI_IOC_MESSAGE(1), &tr) < 0 ? IOR(errno) : 0);
#else
    (void)a;
    (void)u;
    DPUSH(ERR_HW);
#endif
}
static void w_spi_close(void) {
    if (spi_fd >= 0) close(spi_fd);
    spi_fd = -1;
}

// ---------------------------------------------------------------- serial ports
static speed_t baud_const(cell b) {
    switch (b) {
        case 300: return B300;
        case 1200: return B1200;
        case 2400: return B2400;
        case 4800: return B4800;
        case 9600: return B9600;
        case 19200: return B19200;
        case 38400: return B38400;
        case 57600: return B57600;
        case 115200: return B115200;
        case 230400: return B230400;
        case 460800: return B460800;
        case 921600: return B921600;
        default: return 0;
    }
}

static int set_baud(int fd, cell baud) {
    speed_t sp = baud_const(baud);
    if (!sp) return -1;
    struct termios t;
    if (tcgetattr(fd, &t) != 0) return -1;
    cfmakeraw(&t);
    t.c_cflag |= CLOCAL | CREAD;
    t.c_cflag &= ~(tcflag_t)CRTSCTS;
    t.c_cc[VMIN] = 0;
    t.c_cc[VTIME] = 5;
    cfsetispeed(&t, sp);
    cfsetospeed(&t, sp);
    return tcsetattr(fd, TCSANOW, &t);
}

static void w_serial_open(void) {
    // ( c-addr u baud -- fileid ior )
    NEED(3);
    cell baud = DPOP(), u = DPOP();
    char *a = (char *)DPOP();
    char *p = vm_cstr(a, u);
    int fd = p ? open(p, O_RDWR | O_NOCTTY | O_CLOEXEC | O_NONBLOCK) : -1;
    free(p);
    if (fd < 0) {
        DPUSH(0);
        DPUSH(IOR(errno));
        return;
    }
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) & ~O_NONBLOCK);
    if (set_baud(fd, baud) != 0) {
        int e = errno ? errno : EINVAL;
        close(fd);
        DPUSH(0);
        DPUSH(IOR(e));
        return;
    }
    FILE *f = fdopen(fd, "r+");
    if (!f) {
        close(fd);
        DPUSH(0);
        DPUSH(IOR(errno));
        return;
    }
    setvbuf(f, NULL, _IONBF, 0);
    DPUSH(f);
    DPUSH(0);
}

static void w_serial_baud(void) {
    NEED(2);
    FILE *f = (FILE *)DPOP();
    cell baud = DPOP();
    DPUSH(set_baud(fileno(f), baud) == 0 ? 0 : IOR(errno ? errno : EINVAL));
}

static void modem_bit(int bit) {
    NEED(2);
    FILE *f = (FILE *)DPOP();
    cell on = DPOP();
    int b = bit;
    if (ioctl(fileno(f), on ? TIOCMBIS : TIOCMBIC, &b) != 0) THROW(IOR(errno));
}
static void w_serial_dtr(void) { modem_bit(TIOCM_DTR); }
static void w_serial_rts(void) { modem_bit(TIOCM_RTS); }

// ---------------------------------------------------------------- infrared (LIRC)
static char ir_tx_dev[64] = "/dev/lirc0";
static char ir_rx_dev[64] = "/dev/lirc1";
static int ir_tx_fd = -1, ir_rx_fd = -1;
static unsigned ir_carrier = 38000;

static int ir_tx(void) {
    if (ir_tx_fd < 0) {
        ir_tx_fd = open(ir_tx_dev, O_RDWR | O_CLOEXEC);
#if defined(__linux__)
        if (ir_tx_fd >= 0) ioctl(ir_tx_fd, LIRC_SET_SEND_CARRIER, &ir_carrier);
#endif
    }
    return ir_tx_fd;
}

static void w_ir_devices(void) {
    // ( c-addr1 u1 c-addr2 u2 -- ) transmitter and receiver device paths
    NEED(4);
    cell u2 = DPOP();
    char *a2 = (char *)DPOP();
    cell u1 = DPOP();
    char *a1 = (char *)DPOP();
    snprintf(ir_tx_dev, sizeof ir_tx_dev, "%.*s", (int)u1, a1);
    snprintf(ir_rx_dev, sizeof ir_rx_dev, "%.*s", (int)u2, a2);
    if (ir_tx_fd >= 0) close(ir_tx_fd);
    if (ir_rx_fd >= 0) close(ir_rx_fd);
    ir_tx_fd = ir_rx_fd = -1;
}

static void w_ir_carrier(void) {
    NEED(1);
    ir_carrier = (unsigned)DPOP();
#if defined(__linux__)
    if (ir_tx_fd >= 0) ioctl(ir_tx_fd, LIRC_SET_SEND_CARRIER, &ir_carrier);
#endif
}

static cell ir_send_raw(const uint32_t *d, size_t n) {
    if (ir_tx() < 0) return IOR(errno);
    if (n % 2 == 0) n--;  // must end with a pulse
    ssize_t w = write(ir_tx_fd, d, n * sizeof *d);
    return w < 0 ? IOR(errno) : 0;
}

static void w_ir_send(void) {
    // ( addr n -- ior ) n cells of microseconds: pulse space pulse ...
    NEED(2);
    cell n = DPOP();
    cell *a = (cell *)DPOP();
    if (n <= 0 || n > 1024) {
        DPUSH(-24);
        return;
    }
    uint32_t buf[1024];
    for (cell i = 0; i < n; i++) buf[i] = (uint32_t)a[i];
    DPUSH(ir_send_raw(buf, (size_t)n));
}

static void w_ir_nec(void) {
    // ( address command -- ior )
    NEED(2);
    cell cmd = DPOP(), addr = DPOP();
    uint32_t buf[80];
    size_t n = 0;
    buf[n++] = 9000;
    buf[n++] = 4500;
    uint8_t bytes[4];
    if (addr > 255) {
        bytes[0] = (uint8_t)addr;
        bytes[1] = (uint8_t)(addr >> 8);
    } else {
        bytes[0] = (uint8_t)addr;
        bytes[1] = (uint8_t)~addr;
    }
    bytes[2] = (uint8_t)cmd;
    bytes[3] = (uint8_t)~cmd;
    for (int b = 0; b < 4; b++)
        for (int i = 0; i < 8; i++) {
            buf[n++] = 562;
            buf[n++] = (bytes[b] >> i) & 1 ? 1687 : 562;
        }
    buf[n++] = 562;
    DPUSH(ir_send_raw(buf, n));
}

static void w_ir_receive(void) {
    // ( -- scancode true | false )
#if defined(__linux__) && defined(LIRC_MODE_SCANCODE)
    if (ir_rx_fd < 0) {
        ir_rx_fd = open(ir_rx_dev, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (ir_rx_fd < 0) THROW(IOR(errno));
        unsigned mode = LIRC_MODE_SCANCODE;
        ioctl(ir_rx_fd, LIRC_SET_REC_MODE, &mode);
    }
    struct lirc_scancode sc;
    ssize_t r = read(ir_rx_fd, &sc, sizeof sc);
    if (r == (ssize_t)sizeof sc) {
        DPUSH((cell)sc.scancode);
        DPUSH(-1);
        return;
    }
#endif
    DPUSH(0);
}

// ---------------------------------------------------------------- sysfs sensors
static bool read_text(const char *path, char *out, size_t sz) {
    FILE *f = fopen(path, "r");
    if (!f) return false;
    bool ok = fgets(out, (int)sz, f) != NULL;
    fclose(f);
    if (ok) {
        size_t n = strlen(out);
        while (n && (out[n - 1] == '\n' || out[n - 1] == ' ')) out[--n] = 0;
    }
    return ok;
}

static bool power_file(const char *name, char *out, size_t sz) {
    DIR *d = opendir("/sys/class/power_supply");
    if (!d) return false;
    struct dirent *e;
    bool ok = false;
    while ((e = readdir(d)) && !ok) {
        if (e->d_name[0] == '.') continue;
        char p[400];
        snprintf(p, sizeof p, "/sys/class/power_supply/%s/%s", e->d_name, name);
        ok = read_text(p, out, sz);
    }
    closedir(d);
    return ok;
}

static void w_battery(void) {
    char b[32];
    DPUSH(power_file("capacity", b, sizeof b) ? atol(b) : -1);
}
static void w_charging(void) {
    char b[32];
    DPUSH(power_file("status", b, sizeof b) && (!strcmp(b, "Charging") || !strcmp(b, "Full")) ? -1 : 0);
}
static void w_battery_mv(void) {
    char b[32];
    DPUSH(power_file("voltage_now", b, sizeof b) ? atol(b) / 1000 : -1);
}
static void w_cpu_temp(void) {
    char b[32];
    DPUSH(read_text("/sys/class/thermal/thermal_zone0/temp", b, sizeof b) ? atol(b) : -1);
}

extern bool display_backlight_set(int percent);
extern int display_backlight_get(void);
static void w_backlight(void) {
    NEED(1);
    if (!display_backlight_set((int)DPOP())) THROW(IOR(errno ? errno : ENODEV));
}
static void w_backlight_fetch(void) { DPUSH(display_backlight_get()); }

static bool imu_dir(char *out, size_t sz) {
    DIR *d = opendir("/sys/bus/iio/devices");
    if (!d) return false;
    struct dirent *e;
    bool ok = false;
    while ((e = readdir(d)) && !ok) {
        if (strncmp(e->d_name, "iio:device", 10)) continue;
        char p[400];
        snprintf(p, sizeof p, "/sys/bus/iio/devices/%s/in_accel_x_raw", e->d_name);
        if (access(p, R_OK) == 0) {
            snprintf(out, sz, "/sys/bus/iio/devices/%s", e->d_name);
            ok = true;
        }
    }
    closedir(d);
    return ok;
}

static void iio_vec(const char *kind) {
    char dir[300], p[400], b[64];
    if (!imu_dir(dir, sizeof dir)) THROW(ERR_HW);
    snprintf(p, sizeof p, "%s/in_%s_scale", dir, kind);
    double scale = read_text(p, b, sizeof b) ? atof(b) : 1.0;
    const char axes[3] = {'x', 'y', 'z'};
    for (int i = 0; i < 3; i++) {
        snprintf(p, sizeof p, "%s/in_%s_%c_raw", dir, kind, axes[i]);
        if (!read_text(p, b, sizeof b)) THROW(ERR_HW);
        FPUSH(atof(b) * scale);
    }
}
static void w_accel(void) { iio_vec("accel"); }
static void w_gyro(void) { iio_vec("anglvel"); }
static void w_imu_q(void) {
    char dir[300];
    DPUSH(imu_dir(dir, sizeof dir) ? -1 : 0);
}

static void led_write(const char *name, bool on) {
    char p[200];
    snprintf(p, sizeof p, "/sys/class/leds/%s/brightness", name);
    FILE *f = fopen(p, "w");
    if (!f) THROW(IOR(errno));
    fprintf(f, "%d\n", on ? 1 : 0);
    if (fclose(f) != 0) THROW(IOR(errno));
}
static void w_grove_power(void) {
    NEED(1);
    led_write("grove_5v_out", DPOP() != 0);
}
static void w_ext_power(void) {
    NEED(1);
    led_write("ext_5v_out", DPOP() != 0);
}
static void w_grove_i2c(void) { led_write("grove_fun", true); }
static void w_grove_uart(void) { led_write("grove_fun", false); }

void zf_hw_shutdown(void) {
    if (gpio_init_done)
        for (int i = 0; i < MAXPIN; i++) release_pin(i);
}

static const CWord hw_words[] = {
    {"GPIO-CHIP", w_gpio_chip, 0},
    {"OUTPUT", w_output, 0},
    {"INPUT", w_input, 0},
    {"INPUT-PULLUP", w_input_pullup, 0},
    {"INPUT-PULLDOWN", w_input_pulldown, 0},
    {"HIGH", w_high, 0},
    {"LOW", w_low, 0},
    {"PIN!", w_pin_store, 0},
    {"PIN@", w_pin_fetch, 0},
    {"TOGGLE", w_toggle, 0},
    {"RELEASE-PIN", w_release_pin, 0},
    {"I2C-BUS", w_i2c_bus, 0},
    {"I2C-WRITE", w_i2c_write, 0},
    {"I2C-READ", w_i2c_read, 0},
    {"I2C-WRITE-READ", w_i2c_write_read, 0},
    {"I2C-REG@", w_i2c_reg_fetch, 0},
    {"I2C-REG!", w_i2c_reg_store, 0},
    {"I2C-PROBE", w_i2c_probe, 0},
    {"I2C-SCAN", w_i2c_scan, 0},
    {"SPI-OPEN", w_spi_open, 0},
    {"SPI-MODE", w_spi_mode, 0},
    {"SPI-SPEED", w_spi_speed, 0},
    {"SPI-XFER", w_spi_xfer, 0},
    {"SPI-CLOSE", w_spi_close, 0},
    {"SERIAL-OPEN", w_serial_open, 0},
    {"SERIAL-BAUD", w_serial_baud, 0},
    {"SERIAL-DTR", w_serial_dtr, 0},
    {"SERIAL-RTS", w_serial_rts, 0},
    {"IR-DEVICES", w_ir_devices, 0},
    {"IR-CARRIER", w_ir_carrier, 0},
    {"IR-SEND", w_ir_send, 0},
    {"IR-NEC", w_ir_nec, 0},
    {"IR-RECEIVE", w_ir_receive, 0},
    {"BATTERY", w_battery, 0},
    {"CHARGING?", w_charging, 0},
    {"BATTERY-MV", w_battery_mv, 0},
    {"CPU-TEMP", w_cpu_temp, 0},
    {"BACKLIGHT", w_backlight, 0},
    {"BACKLIGHT@", w_backlight_fetch, 0},
    {"ACCEL", w_accel, 0},
    {"GYRO", w_gyro, 0},
    {"IMU?", w_imu_q, 0},
    {"GROVE-POWER", w_grove_power, 0},
    {"EXT-POWER", w_ext_power, 0},
    {"GROVE-I2C", w_grove_i2c, 0},
    {"GROVE-UART", w_grove_uart, 0},
};

void words_hw_init(void) { VM_REGISTER(hw_words); }
