/**
 * @file      main.c
 * @author    Louis Wang
 * @date      2026-02-18
 * @brief     Interactive command-based test application.
 */

/* -------------------------------------------------------------------------- */
/*                              Include Files                                  */
/* -------------------------------------------------------------------------- */

#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <time.h>
#include <unistd.h>
#include <sys/utsname.h>


#include "math_utils.h"
#include "test_suite.h"
#include "version.h"
#include "define.h"

/* -------------------------------------------------------------------------- */
/*                                Definitions                                  */
/* -------------------------------------------------------------------------- */

#define MAX_CMD_LEN     64
#define MAX_ARGS        5
#define MAX_NAME_LEN    16

/* -------------------------------------------------------------------------- */
/*                              Type Definitions                               */
/* -------------------------------------------------------------------------- */

typedef void (*cmd_handler_t)(int argc, char *argv[]);

typedef struct {
    char          name[MAX_NAME_LEN];
    char          desc[64];
    cmd_handler_t handler;
} command_t;

/* -------------------------------------------------------------------------- */
/*                         Forward Declarations                                */
/* -------------------------------------------------------------------------- */

static void cmd_info(int argc, char *argv[]);
static void cmd_help(int argc, char *argv[]);
static void cmd_exit(int argc, char *argv[]);
static void linux_test(int argc, char **argv);
static void cmd_pwd(int argc, char *argv[]);
static void cmd_time(int argc, char *argv[]);
static void cmd_mem(int argc, char *argv[]);
static void cmd_stress(int argc, char *argv[]);
static void cmd_smoke(int argc, char *argv[]);
/* -------------------------------------------------------------------------- */
/*                               Command Table                                 */
/* -------------------------------------------------------------------------- */

static command_t cmd_table[] =
{
    { ".LS", "Linux CMD test",                  linux_test },
    { ".MATH", "Math test: .MATH a b",          cmd_math },
    { ".PWD", "Print current working directory", cmd_pwd },
    { ".TIME", "Print current local time",       cmd_time },
    { ".MEM", "Display memory information",      cmd_mem },
    { ".STRESS", "Stress CPU/memory: .STRESS [seconds] [cpu] [memory_mb]", cmd_stress },
    { ".SMOKE", "Run the automated smoke suite", cmd_smoke },
    { ".INFO", "Print build and version info",  cmd_info },
    { ".HELP", "Show help message",             cmd_help },
    { ".EXIT", "Exit program",                  cmd_exit },
};

static const int cmd_count = sizeof(cmd_table) / sizeof(cmd_table[0]);

/* -------------------------------------------------------------------------- */
/*                              Test Functions                                 */
/* -------------------------------------------------------------------------- */


/* -------------------------------------------------------------------------- */
/*                             Command Handlers                                */
/* -------------------------------------------------------------------------- */

static void linux_test(int argc, char **argv)
{
    DIR *dir;
    struct dirent *entry;
    struct utsname system_info;

    (void)argc;
    (void)argv;
    printf("\n--- Linux Environment Test ---\n");

    printf("[1/2] 列出目錄檔案 (ls):\n");
    dir = opendir(".");
    if (dir == NULL) {
        perror("opendir");
    } else {
        while ((entry = readdir(dir)) != NULL) {
            printf("%s\n", entry->d_name);
        }
        if (closedir(dir) != 0) {
            perror("closedir");
        }
    }

    printf("\n[2/2] 顯示系統核心版本 (uname):\n");
    if (uname(&system_info) == 0) {
        printf("%s %s %s %s %s\n",
               system_info.sysname,
               system_info.nodename,
               system_info.release,
               system_info.version,
               system_info.machine);
    } else {
        perror("uname");
    }

    printf("\n測試完成！\n");
}

static void cmd_pwd(int argc, char *argv[])
{
    char cwd[256];

    (void)argc;
    (void)argv;

    if (getcwd(cwd, sizeof(cwd)) != NULL) {
        printf("Current directory: %s\n", cwd);
    } else {
        perror("getcwd");
    }
}

static void cmd_time(int argc, char *argv[])
{
    time_t now;
    struct tm *local;

    (void)argc;
    (void)argv;

    now = time(NULL);
    local = localtime(&now);
    if (local == NULL) {
        perror("localtime");
        return;
    }

    printf("Local time: %04d-%02d-%02d %02d:%02d:%02d\n",
           local->tm_year + 1900,
           local->tm_mon + 1,
           local->tm_mday,
           local->tm_hour,
           local->tm_min,
           local->tm_sec);
}

static void cmd_mem(int argc, char *argv[])
{
    FILE *memory;
    char line[256];

    (void)argc;
    (void)argv;

    memory = fopen("/proc/meminfo", "r");
    if (memory == NULL) {
        perror("/proc/meminfo");
        return;
    }

    printf("\n--- Memory Information ---\n");
    while (fgets(line, sizeof(line), memory) != NULL) {
        if (strncmp(line, "MemTotal:", 9) == 0
            || strncmp(line, "MemAvailable:", 13) == 0
            || strncmp(line, "SwapTotal:", 10) == 0
            || strncmp(line, "SwapFree:", 9) == 0) {
            fputs(line, stdout);
        }
    }

    if (fclose(memory) != 0) {
        perror("fclose");
    }
}

static void cmd_stress(int argc, char *argv[])
{
    run_stress_command(argc, argv);
}

static void cmd_smoke(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    run_diagnostic_suite_cli("smoke", 0, NULL, NULL);
}

static void cmd_info(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    printf("\n[BUILD INFO] %s %s\n", __DATE__, __TIME__);
    printf("\n[VERSION]    %s%03d_V%03d\n", PROJECT, TSTCODE_SUBVER, TSTCODE_VER);
}

static void cmd_help(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    printf("\n[AVAILABLE COMMANDS]\n");

    for (int i = 0; i < cmd_count; i++) {
        printf("  %-8s - %s\n", cmd_table[i].name, cmd_table[i].desc);
    }
}

static int g_exit_flag = 0;

static void cmd_exit(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    printf("Exiting...\n");
    g_exit_flag = 1;
}

/* -------------------------------------------------------------------------- */
/*                           Command Dispatcher                                */
/* -------------------------------------------------------------------------- */

static void process_command(char *input)
{
    char *argv[MAX_ARGS];
    int argc = 0;

    /* Tokenize input command */
    char *tok = strtok(input, " \t\r\n");
    while (tok && argc < MAX_ARGS) {
        argv[argc++] = tok;
        tok = strtok(NULL, " \t\r\n");
    }

    if (tok != NULL) {
        printf("Too many arguments (maximum %d)\n", MAX_ARGS - 1);
        return;
    }

    if (argc == 0) {
        return;
    }

    /* Check command table */
    for (int i = 0; i < cmd_count; i++) {
        if (strcmp(argv[0], cmd_table[i].name) == 0) {
            cmd_table[i].handler(argc, argv);
            return;
        }
    }

    printf("Unknown command: %s\n", argv[0]);
}

/* SwitchTest() function removed - dead code */
/* Use command interface instead for testing */

/* -------------------------------------------------------------------------- */
/*                                   main()                                    */
/* -------------------------------------------------------------------------- */

static void print_usage(void)
{
    printf("Usage: ModuleTest [options]\n");
    printf("Options:\n");
    printf("  --suite <name>  Run suite (smoke, stress)\n");
    printf("  --json          Print JSON report\n");
    printf("  --log <path>    Write JSON report to path\n");
    printf("  --config <path> Load test suite configuration\n");
    printf("  --help          Show this help\n");
    printf("  --interactive   Start interactive command mode\n");
}

int main(int argc, char *argv[])
{
    const char *suite_name = NULL;
    const char *log_path = NULL;
    const char *config_path = NULL;
    int json_output = 0;
    int interactive = 0;
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--suite") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "Missing suite name\n");
                return 2;
            }
            suite_name = argv[i];
        } else if (strcmp(argv[i], "--json") == 0) {
            json_output = 1;
        } else if (strcmp(argv[i], "--log") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "Missing log path\n");
                return 2;
            }
            log_path = argv[i];
        } else if (strcmp(argv[i], "--config") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "Missing configuration path\n");
                return 2;
            }
            config_path = argv[i];
        } else if (strcmp(argv[i], "--interactive") == 0) {
            interactive = 1;
        } else if (strcmp(argv[i], "--help") == 0
                   || strcmp(argv[i], "-h") == 0) {
            print_usage();
            return 0;
        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            print_usage();
            return 2;
        }
    }

    if (suite_name != NULL) {
        return run_diagnostic_suite_cli(suite_name, json_output, log_path,
                                        config_path);
    }

    if (json_output || log_path != NULL || config_path != NULL) {
        fprintf(stderr, "JSON, log, and config options require --suite <name>\n");
        return 2;
    }

    if (interactive || argc == 1) {
        if (argc == 1) {
            interactive = 1;
        }
    }

    printf("\n[BUILD INFO] %s %s\n", __DATE__, __TIME__);
    printf("\n[VERSION]    %s%03d_V%03d\n", PROJECT, TSTCODE_SUBVER, TSTCODE_VER);

    printf("\n=== Command Test System Ready ===\n");
    printf("\nType .HELP for available commands.\n");

#if EMBEDDED_TEST
    char input_buf[MAX_CMD_LEN];
    while (!g_exit_flag) {

        printf("\n> ");
        if (!fgets(input_buf, sizeof(input_buf), stdin)) {
            break;
        }

        /* Remove trailing newline */
        input_buf[strcspn(input_buf, "\n")] = '\0';

        process_command(input_buf);
    }
#endif

    return 0;
}
