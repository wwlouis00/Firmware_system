/**
 * @file    i2c_test.c
 * @brief   I2C bus scan module test (Linux i2c-dev interface).
 *
 * Usage: .I2C [bus_number]     e.g. .I2C 1  -> scans /dev/i2c-1
 * Probes 7-bit addresses 0x08..0x77 with a zero-length write, the same
 * technique i2cdetect uses. Missing bus -> SKIP, not FAIL, so the same
 * binary runs on a dev PC and on the target board.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>

#include "i2c_test.h"
#include "define.h"

#ifndef I2C_SLAVE
#define I2C_SLAVE 0x0703
#endif

void cmd_i2c(int argc, char *argv[])
{
    int bus = 1;
    char path[32];
    int fd;
    int found = 0;
    int addr;

    if (argc >= 2) {
        char *end = NULL;
        long parsed;
        errno = 0;
        parsed = strtol(argv[1], &end, 10);
        if (errno != 0 || end == argv[1] || *end != '\0'
            || parsed < 0 || parsed > 99) {
            printf("Usage: .I2C [0-99]\n");
            return;
        }
        bus = (int)parsed;
    }
    snprintf(path, sizeof(path), "/dev/i2c-%d", bus);

    fd = open(path, O_RDWR);
    if (fd < 0) {
        printf("[SKIP] I2C bus %s unavailable: %s\n", path, strerror(errno));
        return;
    }

    printf("Scanning %s (0x08-0x77)...\n", path);
    for (addr = 0x08; addr <= 0x77; addr++) {
        if (ioctl(fd, I2C_SLAVE, addr) < 0) {
            continue;
        }
        if (write(fd, NULL, 0) == 0) {
            printf("  found device at 0x%02X\n", addr);
            found++;
        }
    }
    close(fd);
    printf("[%s] I2C scan done, %d device(s) found\n",
           found > 0 ? "PASS" : "FAIL", found);
}
