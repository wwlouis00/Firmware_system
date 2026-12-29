#ifndef GPIO_TEST_H
#define GPIO_TEST_H

/* .GPIO [chip]  - list GPIO chips/lines via /dev/gpiochipN.
 * On hosts without GPIO hardware it reports SKIP instead of failing. */
void cmd_gpio(int argc, char *argv[]);

#endif /* GPIO_TEST_H */
