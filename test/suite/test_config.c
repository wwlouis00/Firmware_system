#define _POSIX_C_SOURCE 200809L

#include "test_config.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char *trim(char *text)
{
    char *end;

    while (*text == ' ' || *text == '\t' || *text == '\r' || *text == '\n') {
        text++;
    }

    end = text + strlen(text);
    while (end > text
           && (end[-1] == ' ' || end[-1] == '\t'
               || end[-1] == '\r' || end[-1] == '\n')) {
        *--end = '\0';
    }

    return text;
}

static int parse_config_int(const char *value,
                            int minimum,
                            int maximum,
                            int *result)
{
    char *end;
    long parsed;

    errno = 0;
    parsed = strtol(value, &end, 10);
    while (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n') {
        end++;
    }
    if (errno != 0 || end == value || *end != '\0'
        || parsed < minimum || parsed > maximum) {
        return -1;
    }

    *result = (int)parsed;
    return 0;
}

void test_config_set_defaults(test_config_t *config)
{
    snprintf(config->smoke_tests, sizeof(config->smoke_tests),
             "system_identity,cpu_online,memory_info,filesystem_storage,"
             "filesystem_write,network_interfaces,system_uptime,cpu_load,"
             "thermal_sensor");
    snprintf(config->stress_tests, sizeof(config->stress_tests),
             "cpu_memory_stress");
    config->stress_default_seconds = 10;
    config->stress_default_cpu_workers = 1;
    config->stress_default_memory_mb = 128;
    config->stress_max_memory_mb = 1024;
    config->stress_max_seconds = 300;
    config->stress_max_cpu_workers = 4;
    config->stress_max_memory_percent = 25;
}

static int set_config_value(test_config_t *config,
                            const char *key,
                            const char *value)
{
    int written;

    if (strcmp(key, "smoke") == 0) {
        written = snprintf(config->smoke_tests, sizeof(config->smoke_tests),
                           "%s", value);
        return written < 0 || (size_t)written >= sizeof(config->smoke_tests)
            ? -1 : 0;
    }
    if (strcmp(key, "stress") == 0) {
        written = snprintf(config->stress_tests, sizeof(config->stress_tests),
                           "%s", value);
        return written < 0 || (size_t)written >= sizeof(config->stress_tests)
            ? -1 : 0;
    }
    if (strcmp(key, "stress_default_seconds") == 0) {
        return parse_config_int(value, 1, TEST_CONFIG_HARD_MAX_STRESS_SECONDS,
                                &config->stress_default_seconds);
    }
    if (strcmp(key, "stress_default_cpu_workers") == 0) {
        return parse_config_int(value, 1, TEST_CONFIG_HARD_MAX_CPU_WORKERS,
                                &config->stress_default_cpu_workers);
    }
    if (strcmp(key, "stress_default_memory_mb") == 0) {
        return parse_config_int(value, TEST_CONFIG_MIN_STRESS_MEMORY_MB, 10240,
                                &config->stress_default_memory_mb);
    }
    if (strcmp(key, "stress_max_memory_mb") == 0) {
        return parse_config_int(value, TEST_CONFIG_MIN_STRESS_MEMORY_MB,
                                TEST_CONFIG_HARD_MAX_MEMORY_MB,
                                &config->stress_max_memory_mb);
    }
    if (strcmp(key, "stress_max_seconds") == 0) {
        return parse_config_int(value, 1, TEST_CONFIG_HARD_MAX_STRESS_SECONDS,
                                &config->stress_max_seconds);
    }
    if (strcmp(key, "stress_max_cpu_workers") == 0) {
        return parse_config_int(value, 1, TEST_CONFIG_HARD_MAX_CPU_WORKERS,
                                &config->stress_max_cpu_workers);
    }
    if (strcmp(key, "stress_max_memory_percent") == 0) {
        return parse_config_int(value, 1, TEST_CONFIG_HARD_MAX_MEMORY_PERCENT,
                                &config->stress_max_memory_percent);
    }
    return -1;
}

int test_config_load(const char *path,
                     test_config_t *config,
                     char *error,
                     size_t error_size)
{
    const char *selected_path = path;
    FILE *file;
    char line[768];
    unsigned long line_number = 0;

    if (config == NULL) {
        return -1;
    }
    test_config_set_defaults(config);

    if (selected_path == NULL) {
        selected_path = getenv("FIRMWARE_TEST_CONFIG");
    }
    if (selected_path == NULL || selected_path[0] == '\0') {
        selected_path = "configs/modules.cfg";
    }

    file = fopen(selected_path, "r");
    if (file == NULL) {
        if (path == NULL && getenv("FIRMWARE_TEST_CONFIG") == NULL
            && errno == ENOENT) {
            return 0;
        }
        snprintf(error, error_size, "cannot open config '%s': %s",
                 selected_path, strerror(errno));
        return -1;
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        char *entry = trim(line);
        char *separator;
        char *key;
        char *value;

        line_number++;
        if (*entry == '\0' || *entry == '#') {
            continue;
        }
        separator = strchr(entry, '=');
        if (separator == NULL) {
            snprintf(error, error_size, "invalid config line %lu",
                     line_number);
            fclose(file);
            return -1;
        }

        *separator = '\0';
        key = trim(entry);
        value = trim(separator + 1);
        if (*key == '\0' || *value == '\0'
            || set_config_value(config, key, value) != 0) {
            snprintf(error, error_size,
                     "invalid config entry at line %lu: %s",
                     line_number, key);
            fclose(file);
            return -1;
        }
    }

    if (ferror(file)) {
        snprintf(error, error_size, "error reading config '%s'",
                 selected_path);
        fclose(file);
        return -1;
    }
    if (fclose(file) != 0) {
        snprintf(error, error_size, "error closing config '%s'",
                 selected_path);
        return -1;
    }

    if (config->stress_default_seconds > config->stress_max_seconds
        || config->stress_default_cpu_workers
            > config->stress_max_cpu_workers
        || config->stress_default_memory_mb > config->stress_max_memory_mb) {
        snprintf(error, error_size,
                 "stress defaults exceed configured safety limits");
        return -1;
    }
    return 0;
}

static int read_cgroup_memory(const char *limit_path,
                             const char *usage_path,
                             unsigned long long *available_bytes)
{
    FILE *limit_file = fopen(limit_path, "r");
    FILE *usage_file;
    char limit_text[64];
    unsigned long long limit;
    unsigned long long usage;

    if (limit_file == NULL) {
        return -1;
    }
    if (fgets(limit_text, sizeof(limit_text), limit_file) == NULL) {
        fclose(limit_file);
        return -1;
    }
    fclose(limit_file);

    if (strncmp(limit_text, "max", 3) == 0) {
        return 1;
    }
    if (sscanf(limit_text, "%llu", &limit) != 1) {
        return -1;
    }

    usage_file = fopen(usage_path, "r");
    if (usage_file == NULL) {
        return -1;
    }
    if (fscanf(usage_file, "%llu", &usage) != 1) {
        fclose(usage_file);
        return -1;
    }
    if (fclose(usage_file) != 0) {
        return -1;
    }

    *available_bytes = limit > usage ? limit - usage : 0;
    return 0;
}

static int available_memory_mb(unsigned long long *memory_mb)
{
    FILE *memory = fopen("/proc/meminfo", "r");
    char line[256];
    unsigned long long available_kb = 0;
    unsigned long long host_available_mb;
    unsigned long long cgroup_available_bytes;
    unsigned long long cgroup_available_mb;
    int found = 0;

    if (memory == NULL) {
        return -1;
    }

    while (fgets(line, sizeof(line), memory) != NULL) {
        if (sscanf(line, "MemAvailable: %llu kB", &available_kb) == 1) {
            found = 1;
            break;
        }
    }

    if (ferror(memory)) {
        fclose(memory);
        return -1;
    }
    if (fclose(memory) != 0 || !found) {
        return -1;
    }

    host_available_mb = available_kb / 1024;
    if (read_cgroup_memory("/sys/fs/cgroup/memory.max",
                           "/sys/fs/cgroup/memory.current",
                           &cgroup_available_bytes) == 0
        || read_cgroup_memory(
            "/sys/fs/cgroup/memory/memory.limit_in_bytes",
            "/sys/fs/cgroup/memory/memory.usage_in_bytes",
            &cgroup_available_bytes) == 0) {
        cgroup_available_mb = cgroup_available_bytes / (1024ULL * 1024ULL);
        *memory_mb =
            cgroup_available_mb < host_available_mb
                ? cgroup_available_mb : host_available_mb;
    } else {
        *memory_mb = host_available_mb;
    }
    return 0;
}

int test_config_resolve_stress(const test_config_t *config,
                               int seconds,
                               int cpu_workers,
                               int memory_mb,
                               int *resolved_seconds,
                               int *resolved_cpu_workers,
                               int *resolved_memory_mb,
                               char *error,
                               size_t error_size)
{
    unsigned long long available_mb;
    unsigned long long safe_memory_mb;
    long online_cpus;

    if (config == NULL || resolved_seconds == NULL
        || resolved_cpu_workers == NULL || resolved_memory_mb == NULL) {
        snprintf(error, error_size, "invalid stress configuration");
        return -1;
    }

    if (available_memory_mb(&available_mb) != 0) {
        snprintf(error, error_size, "cannot determine available memory");
        return -1;
    }
    safe_memory_mb = available_mb
                     * (unsigned long long)config->stress_max_memory_percent
                     / 100ULL;
    if (safe_memory_mb > (unsigned long long)config->stress_max_memory_mb) {
        safe_memory_mb = (unsigned long long)config->stress_max_memory_mb;
    }
    if (safe_memory_mb < TEST_CONFIG_MIN_STRESS_MEMORY_MB) {
        snprintf(error, error_size,
                 "only %llu MB available; at least %d MB is required",
                 available_mb, TEST_CONFIG_MIN_STRESS_MEMORY_MB);
        return -1;
    }

    online_cpus = sysconf(_SC_NPROCESSORS_ONLN);
    if (online_cpus < 1) {
        snprintf(error, error_size, "cannot determine online CPU count");
        return -1;
    }

    *resolved_seconds =
        seconds < 0 ? config->stress_default_seconds : seconds;
    if (*resolved_seconds < 1
        || *resolved_seconds > config->stress_max_seconds) {
        snprintf(error, error_size, "duration must be 1-%d seconds",
                 config->stress_max_seconds);
        return -1;
    }

    *resolved_cpu_workers =
        cpu_workers < 0 ? config->stress_default_cpu_workers : cpu_workers;
    if (*resolved_cpu_workers < 1
        || *resolved_cpu_workers > config->stress_max_cpu_workers
        || *resolved_cpu_workers > online_cpus) {
        snprintf(error, error_size,
                 "CPU workers must be 1-%d and no more than online CPUs",
                 config->stress_max_cpu_workers);
        return -1;
    }

    if (memory_mb < 0) {
        unsigned long long default_mb =
            (unsigned long long)config->stress_default_memory_mb;
        *resolved_memory_mb =
            (int)(default_mb < safe_memory_mb ? default_mb : safe_memory_mb);
    } else {
        *resolved_memory_mb = memory_mb;
    }
    if (*resolved_memory_mb < TEST_CONFIG_MIN_STRESS_MEMORY_MB
        || (unsigned long long)*resolved_memory_mb > safe_memory_mb) {
        snprintf(error, error_size,
                 "memory request exceeds safe limit of %llu MB (%d%% of available)",
                 safe_memory_mb, config->stress_max_memory_percent);
        return -1;
    }
    return 0;
}
