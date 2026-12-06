#ifndef TEST_SUITE_H
#define TEST_SUITE_H

#define TEST_SUITE_MAX_RESULTS 16

typedef enum {
    TEST_RESULT_PASS = 0,
    TEST_RESULT_FAIL = 1,
    TEST_RESULT_SKIP = 2
} test_result_t;

typedef struct {
    const char *name;
    test_result_t result;
    char detail[128];
    long long duration_ms;
} test_result_item_t;

typedef struct {
    const char *suite;
    char generated_at[32];
    char hostname[256];
    char app_version[64];
    test_result_item_t items[TEST_SUITE_MAX_RESULTS];
    int count;
    int passed;
    int failed;
    int skipped;
} test_suite_result_t;

int run_diagnostic_suite(const char *suite_name,
                         const char *config_path,
                         test_suite_result_t *report);
void print_text_report(const test_suite_result_t *report);
int print_json_report(const test_suite_result_t *report,
                      const char *log_path,
                      int stdout_output);
int run_diagnostic_suite_cli(const char *suite_name,
                             int json_output,
                             const char *log_path,
                             const char *config_path);
int run_stress_command(int argc, char *argv[]);

#endif
