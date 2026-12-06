#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L

#include "test_suite.h"
#include "test_config.h"
#include "version.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <glob.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <sys/socket.h>
#include <sys/statvfs.h>
#include <time.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <unistd.h>

#define TEST_SUITE_DETAIL_SIZE 128

static void add_result(test_suite_result_t *report,
                       const char *name,
                       test_result_t result,
                       const char *detail)
{
    test_result_item_t *item;

    if (report->count >= TEST_SUITE_MAX_RESULTS) {
        return;
    }

    item = &report->items[report->count++];
    item->name = name;
    item->result = result;
    snprintf(item->detail, TEST_SUITE_DETAIL_SIZE, "%s",
             detail != NULL ? detail : "");

    if (result == TEST_RESULT_PASS) {
        report->passed++;
    } else if (result == TEST_RESULT_FAIL) {
        report->failed++;
    } else {
        report->skipped++;
    }
}

static int system_identity_test(test_suite_result_t *report)
{
    struct utsname info;
    char detail[TEST_SUITE_DETAIL_SIZE];

    if (uname(&info) != 0) {
        add_result(report, "system_identity", TEST_RESULT_FAIL,
                   "uname failed");
        return -1;
    }

    snprintf(detail, sizeof(detail), "%.40s %.48s (%.32s)",
             info.sysname, info.release, info.machine);
    add_result(report, "system_identity", TEST_RESULT_PASS, detail);
    return 0;
}

static int cpu_test(test_suite_result_t *report)
{
    long online_cpus = sysconf(_SC_NPROCESSORS_ONLN);
    char detail[TEST_SUITE_DETAIL_SIZE];

    if (online_cpus < 1) {
        add_result(report, "cpu_online", TEST_RESULT_FAIL,
                   "cannot determine online CPU count");
        return -1;
    }

    snprintf(detail, sizeof(detail), "%ld CPU(s) online", online_cpus);
    add_result(report, "cpu_online", TEST_RESULT_PASS, detail);
    return 0;
}

static int memory_test(test_suite_result_t *report)
{
    FILE *memory = fopen("/proc/meminfo", "r");
    char line[256];
    unsigned long total_kb = 0;
    unsigned long available_kb = 0;
    int found_total = 0;
    int found_available = 0;
    char detail[TEST_SUITE_DETAIL_SIZE];

    if (memory == NULL) {
        add_result(report, "memory_info", TEST_RESULT_FAIL,
                   "/proc/meminfo unavailable");
        return -1;
    }

    while (fgets(line, sizeof(line), memory) != NULL) {
        if (sscanf(line, "MemTotal: %lu kB", &total_kb) == 1) {
            found_total = 1;
        } else if (sscanf(line, "MemAvailable: %lu kB", &available_kb) == 1) {
            found_available = 1;
        }
    }
    if (ferror(memory)) {
        fclose(memory);
        add_result(report, "memory_info", TEST_RESULT_FAIL,
                   "error reading /proc/meminfo");
        return -1;
    }
    if (fclose(memory) != 0) {
        add_result(report, "memory_info", TEST_RESULT_FAIL,
                   "error closing /proc/meminfo");
        return -1;
    }

    if (!found_total || !found_available || total_kb == 0) {
        add_result(report, "memory_info", TEST_RESULT_FAIL,
                   "required memory fields not found");
        return -1;
    }

    snprintf(detail, sizeof(detail), "%lu MB total, %lu MB available",
             total_kb / 1024, available_kb / 1024);
    add_result(report, "memory_info", TEST_RESULT_PASS, detail);
    return 0;
}

static int storage_test(test_suite_result_t *report)
{
    struct statvfs stats;
    unsigned long long available_mb;
    unsigned long long block_size;
    char detail[TEST_SUITE_DETAIL_SIZE];

    if (statvfs(".", &stats) != 0) {
        add_result(report, "filesystem_storage", TEST_RESULT_FAIL,
                   "cannot read working-directory filesystem capacity");
        return -1;
    }

    block_size = stats.f_frsize != 0
                     ? (unsigned long long)stats.f_frsize
                     : (unsigned long long)stats.f_bsize;
    available_mb = (unsigned long long)stats.f_bavail
                   * block_size
                   / (1024ULL * 1024ULL);
    snprintf(detail, sizeof(detail), "%llu MB available on working filesystem",
             available_mb);
    add_result(report, "filesystem_storage", TEST_RESULT_PASS, detail);
    return 0;
}

static int filesystem_write_test(test_suite_result_t *report)
{
    static const char expected[] = "firmware-test";
    char actual[sizeof(expected)];
    FILE *temporary = tmpfile();

    if (temporary == NULL) {
        add_result(report, "filesystem_write", TEST_RESULT_FAIL,
                   "cannot create temporary file");
        return -1;
    }

    if (fwrite(expected, 1, sizeof(expected), temporary) != sizeof(expected)
        || fflush(temporary) != 0
        || fseek(temporary, 0, SEEK_SET) != 0
        || fread(actual, 1, sizeof(actual), temporary) != sizeof(actual)
        || memcmp(expected, actual, sizeof(expected)) != 0) {
        fclose(temporary);
        add_result(report, "filesystem_write", TEST_RESULT_FAIL,
                   "temporary file write/read check failed");
        return -1;
    }

    if (fclose(temporary) != 0) {
        add_result(report, "filesystem_write", TEST_RESULT_FAIL,
                   "cannot close temporary file");
        return -1;
    }

    add_result(report, "filesystem_write", TEST_RESULT_PASS,
               "temporary file write/read verified");
    return 0;
}

static int network_interface_test(test_suite_result_t *report)
{
    struct ifaddrs *interfaces;
    struct ifaddrs *interface;
    int active_ip_addresses = 0;
    char detail[TEST_SUITE_DETAIL_SIZE];

    if (getifaddrs(&interfaces) != 0) {
        add_result(report, "network_interfaces", TEST_RESULT_FAIL,
                   "getifaddrs failed");
        return -1;
    }

    for (interface = interfaces; interface != NULL; interface = interface->ifa_next) {
        if (interface->ifa_addr != NULL
            && (interface->ifa_addr->sa_family == AF_INET
                || interface->ifa_addr->sa_family == AF_INET6)
            && (interface->ifa_flags & IFF_UP) != 0
            && (interface->ifa_flags & IFF_LOOPBACK) == 0) {
            active_ip_addresses++;
        }
    }
    freeifaddrs(interfaces);

    if (active_ip_addresses == 0) {
        add_result(report, "network_interfaces", TEST_RESULT_SKIP,
                   "no active non-loopback IP interface");
        return 0;
    }

    snprintf(detail, sizeof(detail), "%d active non-loopback IP address(es)",
             active_ip_addresses);
    add_result(report, "network_interfaces", TEST_RESULT_PASS, detail);
    return 0;
}

static int uptime_test(test_suite_result_t *report)
{
    FILE *uptime = fopen("/proc/uptime", "r");
    double seconds;
    char detail[TEST_SUITE_DETAIL_SIZE];

    if (uptime == NULL) {
        add_result(report, "system_uptime", TEST_RESULT_SKIP,
                   "/proc/uptime unavailable");
        return -1;
    }

    if (fscanf(uptime, "%lf", &seconds) != 1 || seconds < 0.0) {
        fclose(uptime);
        add_result(report, "system_uptime", TEST_RESULT_FAIL,
                   "invalid /proc/uptime data");
        return -1;
    }

    if (fclose(uptime) != 0) {
        add_result(report, "system_uptime", TEST_RESULT_FAIL,
                   "cannot close /proc/uptime");
        return -1;
    }

    snprintf(detail, sizeof(detail), "%.1f hours",
             seconds / 3600.0);
    add_result(report, "system_uptime", TEST_RESULT_PASS, detail);
    return 0;
}

static int cpu_load_test(test_suite_result_t *report)
{
    FILE *load = fopen("/proc/loadavg", "r");
    double one_minute;
    double five_minutes;
    double fifteen_minutes;
    char detail[TEST_SUITE_DETAIL_SIZE];

    if (load == NULL) {
        add_result(report, "cpu_load", TEST_RESULT_SKIP,
                   "/proc/loadavg unavailable");
        return -1;
    }

    if (fscanf(load, "%lf %lf %lf",
               &one_minute, &five_minutes, &fifteen_minutes) != 3) {
        fclose(load);
        add_result(report, "cpu_load", TEST_RESULT_FAIL,
                   "invalid /proc/loadavg data");
        return -1;
    }
    if (fclose(load) != 0) {
        add_result(report, "cpu_load", TEST_RESULT_FAIL,
                   "cannot close /proc/loadavg");
        return -1;
    }

    snprintf(detail, sizeof(detail), "1/5/15 min: %.2f %.2f %.2f",
             one_minute, five_minutes, fifteen_minutes);
    add_result(report, "cpu_load", TEST_RESULT_PASS, detail);
    return 0;
}

static int thermal_sensor_test(test_suite_result_t *report)
{
    glob_t paths;
    size_t i;
    int result;
    char detail[TEST_SUITE_DETAIL_SIZE];
    char type_path[256];

    result = glob("/sys/class/thermal/thermal_zone*/type",
                  0, NULL, &paths);
    if (result == GLOB_NOMATCH) {
        add_result(report, "thermal_sensor", TEST_RESULT_SKIP,
                   "thermal sensor unavailable");
        return 0;
    }
    if (result != 0) {
        add_result(report, "thermal_sensor", TEST_RESULT_FAIL,
                   "cannot enumerate thermal sensors");
        return -1;
    }

    for (i = 0; i < paths.gl_pathc; i++) {
        FILE *type_file;
        FILE *temperature;
        char type[96];
        long milli_celsius;
        char *slash;

        type_file = fopen(paths.gl_pathv[i], "r");
        if (type_file == NULL) {
            continue;
        }
        if (fgets(type, sizeof(type), type_file) == NULL) {
            fclose(type_file);
            continue;
        }
        if (fclose(type_file) != 0) {
            continue;
        }
        type[strcspn(type, "\r\n")] = '\0';

        result = snprintf(type_path, sizeof(type_path), "%s", paths.gl_pathv[i]);
        if (result < 0 || (size_t)result >= sizeof(type_path)) {
            continue;
        }
        slash = strrchr(type_path, '/');
        if (slash == NULL) {
            continue;
        }
        snprintf(slash, (size_t)(type_path + sizeof(type_path) - slash),
                 "/temp");
        temperature = fopen(type_path, "r");
        if (temperature == NULL) {
            continue;
        }
        if (fscanf(temperature, "%ld", &milli_celsius) != 1) {
            fclose(temperature);
            continue;
        }
        if (fclose(temperature) != 0) {
            continue;
        }
        if (milli_celsius >= -50000
            && milli_celsius <= 200000) {
            snprintf(detail, sizeof(detail), "%s: %.1f C", type,
                     (double)milli_celsius / 1000.0);
            globfree(&paths);
            add_result(report, "thermal_sensor", TEST_RESULT_PASS, detail);
            return 0;
        }
    }

    globfree(&paths);
    add_result(report, "thermal_sensor", TEST_RESULT_SKIP,
               "no readable thermal sensor");
    return 0;
}

static int execute_stress(int seconds, int cpu_workers, int memory_mb)
{
    pid_t pid;
    int status;
    char timeout_arg[32];
    char cpu_arg[32];
    char memory_workers_arg[8] = "1";
    char memory_bytes_arg[32];

    snprintf(timeout_arg, sizeof(timeout_arg), "%ds", seconds);
    snprintf(cpu_arg, sizeof(cpu_arg), "%d", cpu_workers);
    snprintf(memory_bytes_arg, sizeof(memory_bytes_arg), "%dM", memory_mb);

    pid = fork();
    if (pid < 0) {
        return -1;
    }
    if (pid == 0) {
        if (dup2(STDERR_FILENO, STDOUT_FILENO) < 0) {
            _exit(126);
        }
        execlp("stress-ng", "stress-ng",
               "--timeout", timeout_arg,
               "--cpu", cpu_arg,
               "--vm", memory_workers_arg,
               "--vm-bytes", memory_bytes_arg,
               "--metrics-brief",
               (char *)NULL);
        _exit(127);
    }

    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) {
            return -1;
        }
    }

    if (WIFEXITED(status)) {
        return WEXITSTATUS(status);
    }
    if (WIFSIGNALED(status)) {
        return 128 + WTERMSIG(status);
    }
    return -1;
}

static void record_stress_result(test_suite_result_t *report,
                                 int seconds,
                                 int cpu_workers,
                                 int memory_mb)
{
    char detail[TEST_SUITE_DETAIL_SIZE];
    int status = execute_stress(seconds, cpu_workers, memory_mb);

    if (status == 0) {
        snprintf(detail, sizeof(detail), "%d s, %d CPU, %d MB",
                 seconds, cpu_workers, memory_mb);
        add_result(report, "cpu_memory_stress", TEST_RESULT_PASS, detail);
    } else if (status == 127) {
        add_result(report, "cpu_memory_stress", TEST_RESULT_SKIP,
                   "stress-ng not installed");
    } else {
        snprintf(detail, sizeof(detail), "stress-ng exit status %d", status);
        add_result(report, "cpu_memory_stress", TEST_RESULT_FAIL, detail);
    }
}

static int stress_test(test_suite_result_t *report,
                       const test_config_t *config)
{
    int seconds;
    int cpu_workers;
    int memory_mb;
    char error[TEST_SUITE_DETAIL_SIZE];

    if (test_config_resolve_stress(config, -1, -1, -1,
                                   &seconds, &cpu_workers, &memory_mb,
                                   error, sizeof(error)) != 0) {
        add_result(report, "cpu_memory_stress", TEST_RESULT_FAIL, error);
        return -1;
    }

    record_stress_result(report, seconds, cpu_workers, memory_mb);
    return report->items[report->count - 1].result == TEST_RESULT_PASS ? 0 : -1;
}

static int parse_command_integer(const char *text, int minimum, int maximum)
{
    char *end;
    long value;

    errno = 0;
    value = strtol(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0'
        || value < minimum || value > maximum) {
        return -1;
    }
    return (int)value;
}

int run_stress_command(int argc, char *argv[])
{
    test_config_t config;
    int seconds = -1;
    int cpu_workers = -1;
    int memory_mb = -1;
    int resolved_seconds;
    int resolved_cpu_workers;
    int resolved_memory_mb;
    char error[TEST_SUITE_DETAIL_SIZE];

    if (argc > 4) {
        fprintf(stderr, "Usage: .STRESS [seconds] [cpu_workers] [memory_mb]\n");
        return 2;
    }
    if (test_config_load(NULL, &config, error, sizeof(error)) != 0) {
        fprintf(stderr, "Configuration error: %s\n", error);
        return 2;
    }

    if (argc >= 2) {
        seconds = parse_command_integer(
            argv[1], 1, TEST_CONFIG_HARD_MAX_STRESS_SECONDS);
        if (seconds < 0) {
            fprintf(stderr, "Invalid stress duration\n");
            return 2;
        }
    }
    if (argc >= 3) {
        cpu_workers = parse_command_integer(
            argv[2], 1, TEST_CONFIG_HARD_MAX_CPU_WORKERS);
        if (cpu_workers < 0) {
            fprintf(stderr, "Invalid CPU worker count\n");
            return 2;
        }
    }
    if (argc >= 4) {
        memory_mb = parse_command_integer(argv[3], 1, 10240);
        if (memory_mb < 0) {
            fprintf(stderr, "Invalid memory amount\n");
            return 2;
        }
    }

    if (test_config_resolve_stress(&config, seconds, cpu_workers, memory_mb,
                                   &resolved_seconds, &resolved_cpu_workers,
                                   &resolved_memory_mb, error,
                                   sizeof(error)) != 0) {
        fprintf(stderr, "Unsafe stress request: %s\n", error);
        return 2;
    }

    printf("\n--- Stress App Test ---\n");
    printf("Duration: %d seconds, CPU workers: %d, Memory: %d MB\n",
           resolved_seconds, resolved_cpu_workers, resolved_memory_mb);
    printf("Running stress-ng...\n");

    {
        int status = execute_stress(resolved_seconds, resolved_cpu_workers,
                                    resolved_memory_mb);
        if (status == 0) {
            printf("Stress test completed successfully.\n");
            return 0;
        }
        if (status == 127) {
            fprintf(stderr, "stress-ng is not installed\n");
        } else {
            fprintf(stderr, "stress-ng failed with exit status %d\n", status);
        }
        return 1;
    }
}

typedef int (*test_function_t)(test_suite_result_t *report);

typedef struct {
    const char *name;
    test_function_t test;
} test_definition_t;

static const test_definition_t test_registry[] = {
    { "system_identity", system_identity_test },
    { "cpu_online", cpu_test },
    { "memory_info", memory_test },
    { "filesystem_storage", storage_test },
    { "filesystem_write", filesystem_write_test },
    { "network_interfaces", network_interface_test },
    { "system_uptime", uptime_test },
    { "cpu_load", cpu_load_test },
    { "thermal_sensor", thermal_sensor_test },
    { "cpu_memory_stress", NULL },
};

static void run_timed_test(test_suite_result_t *report,
                           test_function_t test,
                           const test_config_t *config)
{
    struct timespec start;
    struct timespec end;
    int result_index = report->count;
    int have_start = clock_gettime(CLOCK_MONOTONIC, &start) == 0;

    if (test != NULL) {
        test(report);
    } else {
        stress_test(report, config);
    }

    if (report->count > result_index) {
        test_result_item_t *item = &report->items[report->count - 1];

        if (have_start && clock_gettime(CLOCK_MONOTONIC, &end) == 0) {
            item->duration_ms =
                (long long)(end.tv_sec - start.tv_sec) * 1000LL
                + (end.tv_nsec - start.tv_nsec) / 1000000LL;
        } else {
            item->duration_ms = -1;
        }
    }
}

static int run_configured_tests(const char *test_list,
                                test_suite_result_t *report,
                                const test_config_t *config,
                                char *error,
                                size_t error_size)
{
    const test_definition_t *selected[TEST_SUITE_MAX_RESULTS];
    char list[512];
    char *save = NULL;
    char *name;
    int test_count = 0;
    int written;

    written = snprintf(list, sizeof(list), "%s", test_list);
    if (written < 0 || (size_t)written >= sizeof(list)) {
        snprintf(error, error_size, "test list is too long");
        return -1;
    }

    for (name = strtok_r(list, ",", &save);
         name != NULL;
         name = strtok_r(NULL, ",", &save)) {
        size_t i;
        int found = 0;

        while (*name == ' ' || *name == '\t') {
            name++;
        }
        name[strcspn(name, " \t\r\n")] = '\0';
        if (*name == '\0') {
            snprintf(error, error_size, "empty test name in suite config");
            return -1;
        }

        for (i = 0; i < sizeof(test_registry) / sizeof(test_registry[0]); i++) {
            if (strcmp(name, test_registry[i].name) == 0) {
                if (test_count >= TEST_SUITE_MAX_RESULTS) {
                    snprintf(error, error_size,
                             "suite exceeds the maximum of %d tests",
                             TEST_SUITE_MAX_RESULTS);
                    return -1;
                }
                selected[test_count] = &test_registry[i];
                found = 1;
                test_count++;
                break;
            }
        }
        if (!found) {
            snprintf(error, error_size, "unknown test '%s' in suite config",
                     name);
            return -1;
        }
    }

    if (test_count == 0) {
        snprintf(error, error_size, "suite has no tests configured");
        return -1;
    }

    for (int i = 0; i < test_count; i++) {
        run_timed_test(report, selected[i]->test, config);
    }
    return 0;
}

static void set_report_metadata(test_suite_result_t *report)
{
    time_t now = time(NULL);
    struct tm utc_time;

    if (now != (time_t)-1 && gmtime_r(&now, &utc_time) != NULL) {
        strftime(report->generated_at, sizeof(report->generated_at),
                 "%Y-%m-%dT%H:%M:%SZ", &utc_time);
    } else {
        snprintf(report->generated_at, sizeof(report->generated_at), "unknown");
    }

    if (gethostname(report->hostname, sizeof(report->hostname)) != 0) {
        snprintf(report->hostname, sizeof(report->hostname), "unknown");
    }
    report->hostname[sizeof(report->hostname) - 1] = '\0';

    snprintf(report->app_version, sizeof(report->app_version),
             "%s%03d_V%03d", PROJECT, TSTCODE_SUBVER, TSTCODE_VER);
}

int run_diagnostic_suite(const char *suite_name,
                         const char *config_path,
                         test_suite_result_t *report)
{
    test_config_t config;
    char error[TEST_SUITE_DETAIL_SIZE];
    const char *test_list;

    if (report == NULL || suite_name == NULL) {
        return -1;
    }

    if (test_config_load(config_path, &config, error, sizeof(error)) != 0) {
        fprintf(stderr, "Configuration error: %s\n", error);
        return -1;
    }

    memset(report, 0, sizeof(*report));
    report->suite = suite_name;
    set_report_metadata(report);

    if (strcmp(suite_name, "smoke") == 0) {
        test_list = config.smoke_tests;
    } else if (strcmp(suite_name, "stress") == 0) {
        test_list = config.stress_tests;
    } else {
        return -1;
    }

    if (run_configured_tests(test_list, report, &config,
                             error, sizeof(error)) != 0) {
        fprintf(stderr, "Configuration error: %s\n", error);
        return -1;
    }

    return report->failed == 0 ? 0 : 1;
}

void print_text_report(const test_suite_result_t *report)
{
    int i;
    const char *overall =
        report->failed > 0 ? "FAIL" :
        report->skipped > 0 ? "PASS WITH SKIPS" : "PASS";

    printf("\nFirmware %s Test Report: %s\n", report->suite, overall);
    printf("========================\n");
    printf("Time: %s  Host: %s  Version: %s\n",
           report->generated_at, report->hostname, report->app_version);
    for (i = 0; i < report->count; i++) {
        const char *status =
            report->items[i].result == TEST_RESULT_PASS ? "PASS" :
            report->items[i].result == TEST_RESULT_FAIL ? "FAIL" : "SKIP";
        printf("[%-4s] %-20s %s",
               status,
               report->items[i].name,
               report->items[i].detail);
        if (report->items[i].duration_ms >= 0) {
            printf(" (%lld ms)", report->items[i].duration_ms);
        }
        putchar('\n');
    }
    printf("\nSummary: %d passed, %d failed, %d skipped\n",
           report->passed, report->failed, report->skipped);
}

static int print_json_string(FILE *output, const char *value)
{
    const unsigned char *cursor = (const unsigned char *)value;

    if (fputc('"', output) == EOF) {
        return -1;
    }

    while (*cursor != '\0') {
        if (*cursor == '"' || *cursor == '\\') {
            if (fputc('\\', output) == EOF
                || fputc(*cursor, output) == EOF) {
                return -1;
            }
        } else if (*cursor < 0x20) {
            if (fprintf(output, "\\u%04x", (unsigned int)*cursor) < 0) {
                return -1;
            }
        } else if (fputc(*cursor, output) == EOF) {
            return -1;
        }
        cursor++;
    }

    return fputc('"', output) == EOF ? -1 : 0;
}

static int write_json_report(FILE *output,
                             const test_suite_result_t *report)
{
    int i;
    const char *overall =
        report->failed > 0 ? "fail" :
        report->skipped > 0 ? "pass_with_skips" : "pass";

    if (fprintf(output,
                "{\n"
                "  \"suite\": ") < 0
        || print_json_string(output, report->suite) != 0
        || fprintf(output, ",\n  \"result\": \"%s\",\n  \"generated_at\": ",
                   overall) < 0
        || print_json_string(output, report->generated_at) != 0
        || fprintf(output, ",\n  \"hostname\": ") < 0
        || print_json_string(output, report->hostname) != 0
        || fprintf(output, ",\n  \"app_version\": ") < 0
        || print_json_string(output, report->app_version) != 0
        || fprintf(output,
                   ",\n"
                   "  \"summary\": {\"passed\": %d, \"failed\": %d, \"skipped\": %d},\n"
                   "  \"tests\": [\n",
                   report->passed, report->failed, report->skipped) < 0) {
        return -1;
    }

    for (i = 0; i < report->count; i++) {
        const char *status =
            report->items[i].result == TEST_RESULT_PASS ? "pass" :
            report->items[i].result == TEST_RESULT_FAIL ? "fail" : "skip";

        if (fprintf(output, "    {\"name\":") < 0
            || print_json_string(output, report->items[i].name) != 0
            || fprintf(output, ",\"status\":\"%s\",\"detail\":",
                       status) < 0
            || print_json_string(output, report->items[i].detail) != 0
            || fprintf(output, ",\"duration_ms\":") < 0) {
            return -1;
        }
        if (report->items[i].duration_ms < 0) {
            if (fprintf(output, "null") < 0) {
                return -1;
            }
        } else if (fprintf(output, "%lld",
                           report->items[i].duration_ms) < 0) {
            return -1;
        }
        if (fprintf(output, "}%s\n",
                       i + 1 < report->count ? "," : "") < 0) {
            return -1;
        }
    }

    if (fprintf(output, "  ]\n}\n") < 0 || fflush(output) != 0) {
        return -1;
    }
    return 0;
}

int print_json_report(const test_suite_result_t *report,
                      const char *log_path,
                      int stdout_output)
{
    FILE *log = NULL;
    int result = 0;

    if (log_path != NULL) {
        log = fopen(log_path, "w");
        if (log == NULL) {
            fprintf(stderr, "Cannot open log '%s': %s\n",
                    log_path, strerror(errno));
            return -1;
        }
    }

    if (stdout_output && write_json_report(stdout, report) != 0) {
        fprintf(stderr, "Failed to write JSON report to stdout\n");
        result = -1;
    }

    if (log != NULL) {
        if (write_json_report(log, report) != 0) {
            fprintf(stderr, "Failed to write JSON report to '%s'\n", log_path);
            result = -1;
        }
        if (fclose(log) != 0) {
            fprintf(stderr, "Failed to close log '%s': %s\n",
                    log_path, strerror(errno));
            result = -1;
        }
        if (result == 0) {
            fprintf(stderr, "Report written to %s\n", log_path);
        }
    }

    return result;
}

int run_diagnostic_suite_cli(const char *suite_name,
                             int json_output,
                             const char *log_path,
                             const char *config_path)
{
    test_suite_result_t report;
    int exit_code;

    if (suite_name == NULL) {
        fprintf(stderr, "A suite name is required\n");
        return 2;
    }
    if (strcmp(suite_name, "smoke") != 0
        && strcmp(suite_name, "stress") != 0) {
        fprintf(stderr, "Unknown suite: %s\n", suite_name);
        return 2;
    }

    exit_code = run_diagnostic_suite(suite_name, config_path, &report);
    if (exit_code < 0) {
        return 2;
    }
    if (json_output) {
        if (print_json_report(&report, log_path, 1) != 0) {
            return 2;
        }
    } else {
        if (log_path != NULL
            && print_json_report(&report, log_path, 0) != 0) {
            return 2;
        }
        print_text_report(&report);
    }

    return exit_code;
}
