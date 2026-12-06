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
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <time.h>
#include <unistd.h>
#include <sys/utsname.h>
#include <sys/wait.h>


#include "math_utils.h"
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

static int parse_positive_int(const char *text, int minimum, int maximum, int *value)
{
    char *end;
    long parsed;

    errno = 0;
    parsed = strtol(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0'
        || parsed < minimum || parsed > maximum) {
        return 0;
    }

    *value = (int)parsed;
    return 1;
}

static void cmd_stress(int argc, char *argv[])
{
    int seconds = 10;
    int cpu_workers = 1;
    int memory_mb = 128;
    pid_t pid;
    int status;
    char timeout_arg[32];
    char cpu_arg[32];
    char memory_arg[32];
    char memory_bytes[32];

    if (argc > 4) {
        printf("Usage: .STRESS [seconds] [cpu_workers] [memory_mb]\n");
        return;
    }

    if (argc >= 2
        && !parse_positive_int(argv[1], 1, 3600, &seconds)) {
        printf("Error: seconds must be between 1 and 3600\n");
        return;
    }
    if (argc >= 3
        && !parse_positive_int(argv[2], 1, 256, &cpu_workers)) {
        printf("Error: cpu_workers must be between 1 and 256\n");
        return;
    }
    if (argc >= 4
        && !parse_positive_int(argv[3], 1, 10240, &memory_mb)) {
        printf("Error: memory_mb must be between 1 and 10240\n");
        return;
    }

    snprintf(timeout_arg, sizeof(timeout_arg), "%ds", seconds);
    snprintf(cpu_arg, sizeof(cpu_arg), "%d", cpu_workers);
    snprintf(memory_bytes, sizeof(memory_bytes), "%dM", memory_mb);
    snprintf(memory_arg, sizeof(memory_arg), "1");

    pid = fork();
    if (pid < 0) {
        perror("fork");
        return;
    }
    if (pid == 0) {
        execlp("stress-ng", "stress-ng",
               "--timeout", timeout_arg,
               "--cpu", cpu_arg,
               "--vm", memory_arg,
               "--vm-bytes", memory_bytes,
               "--metrics-brief",
               (char *)NULL);
        perror("stress-ng");
        _exit(127);
    }

    printf("\n--- Stress App Test ---\n");
    printf("Duration: %d seconds, CPU workers: %d, Memory: %d MB\n",
           seconds, cpu_workers, memory_mb);
    printf("Running stress-ng...\n");

    if (waitpid(pid, &status, 0) < 0) {
        perror("waitpid");
        return;
    }

    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
        printf("Stress test completed successfully.\n");
    } else if (WIFEXITED(status)) {
        printf("Stress test failed with exit code %d.\n",
               WEXITSTATUS(status));
    } else if (WIFSIGNALED(status)) {
        printf("Stress test terminated by signal %d.\n",
               WTERMSIG(status));
    }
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
    char *tok = strtok(input, " ");
    while (tok && argc < MAX_ARGS) {
        argv[argc++] = tok;
        tok = strtok(NULL, " ");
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

int main(void)
{
    printf("\n[BUILD INFO] %s %s\n", __DATE__, __TIME__);
    printf("\n[VERSION]    %s%03d_V%03d\n", PROJECT, TSTCODE_SUBVER, TSTCODE_VER);

    printf("\n=== Command Test System Ready ===\n");
    printf("\nType .HELP for available commands.\n");

#if EMBEDDED_TEST
    char input_buf[MAX_CMD_LEN];
    while (!g_exit_flag) {

        printf("\n> ");
        if (!fgets(input_buf, sizeof(input_buf), stdin)) {
            continue;
        }

        /* Remove trailing newline */
        input_buf[strcspn(input_buf, "\n")] = '\0';

        process_command(input_buf);
    }
#endif

    return 0;
}
