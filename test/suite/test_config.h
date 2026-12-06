#ifndef TEST_CONFIG_H
#define TEST_CONFIG_H

#include <stddef.h>

#define TEST_CONFIG_HARD_MAX_STRESS_SECONDS 600
#define TEST_CONFIG_HARD_MAX_CPU_WORKERS 8
#define TEST_CONFIG_HARD_MAX_MEMORY_PERCENT 25
#define TEST_CONFIG_HARD_MAX_MEMORY_MB 2048
#define TEST_CONFIG_MIN_STRESS_MEMORY_MB 16

typedef struct {
    char smoke_tests[512];
    char stress_tests[128];
    int stress_default_seconds;
    int stress_default_cpu_workers;
    int stress_default_memory_mb;
    int stress_max_memory_mb;
    int stress_max_seconds;
    int stress_max_cpu_workers;
    int stress_max_memory_percent;
} test_config_t;

void test_config_set_defaults(test_config_t *config);
int test_config_load(const char *path,
                     test_config_t *config,
                     char *error,
                     size_t error_size);
int test_config_resolve_stress(const test_config_t *config,
                               int seconds,
                               int cpu_workers,
                               int memory_mb,
                               int *resolved_seconds,
                               int *resolved_cpu_workers,
                               int *resolved_memory_mb,
                               char *error,
                               size_t error_size);

#endif
