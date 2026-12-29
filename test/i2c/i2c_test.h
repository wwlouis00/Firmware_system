#ifndef I2C_TEST_H
#define I2C_TEST_H

/* .I2C [bus]  - scan an I2C bus (default /dev/i2c-1) for responding devices.
 * On hosts without I2C hardware it reports SKIP instead of failing. */
void cmd_i2c(int argc, char *argv[]);

#endif /* I2C_TEST_H */
