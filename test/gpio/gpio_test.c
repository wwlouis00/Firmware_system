/**
 * @file    gpio_test.c
 * @brief   GPIO chip information module test (Linux GPIO character device).
 *
 * Usage: .GPIO [chip_number]   e.g. .GPIO 0  -> /dev/gpiochip0
 * Reports chip name/label and line count. Missing chip -> SKIP.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>

#include "gpio_test.h"
#include "define.h"

/* Minimal subset of <linux/gpio.h> to avoid a kernel-headers dependency. */
struct gpiochip_info_min {
    char name[32];
    char label[32];
    unsigned int lines;
};
#ifndef GPIO_GET_CHIPINFO_IOCTL
#define GPIO_GET_CHIPINFO_IOCTL 0x8044B401UL
#endif

void cmd_gpio(int argc, char *argv[])
{
    int chip = 0;
    char path[32];
    int fd;
    struct gpiochip_info_min info;

    if (argc >= 2) {
        char *end = NULL;
        long parsed;
        errno = 0;
        parsed = strtol(argv[1], &end, 10);
        if (errno != 0 || end == argv[1] || *end != '\0'
            || parsed < 0 || parsed > 99) {
            printf("Usage: .GPIO [0-99]\n");
            return;
        }
        chip = (int)parsed;
    }
    snprintf(path, sizeof(path), "/dev/gpiochip%d", chip);

    fd = open(path, O_RDONLY);
    if (fd < 0) {
        printf("[SKIP] GPIO chip %s unavailable: %s\n", path, strerror(errno));
        return;
    }
    memset(&info, 0, sizeof(info));
    if (ioctl(fd, GPIO_GET_CHIPINFO_IOCTL, &info) < 0) {
        printf("[FAIL] GPIO_GET_CHIPINFO on %s: %s\n", path, strerror(errno));
        close(fd);
        return;
    }
    close(fd);
    printf("[PASS] %s name=%s label=%s lines=%u\n",
           path, info.name, info.label, info.lines);
}
