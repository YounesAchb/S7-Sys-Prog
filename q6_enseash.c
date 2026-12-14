#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
#include <time.h>
#include <sys/types.h>
#include <sys/wait.h>

#define WELCOME_MSG "Welcome to ENSEA Tiny Shell.\nType 'exit' to quit.\n"
#define PROMPT "enseash % "
#define PROMPT_EXIT_FORMAT "enseash [exit:%d|%ldms] %% "
#define PROMPT_SIGNAL_FORMAT "enseash [sign:%d|%ldms] %% "
#define BYE_MSG "Bye bye...\n"
#define NEWLINE "\n"
#define EXIT_COMMAND "exit"
#define WRITE_ERROR_MSG "Error: write failed\n"
#define READ_ERROR_MSG "Error: read failed\n"
#define FORK_ERROR_MSG "Error: fork failed\n"
#define EXEC_ERROR_MSG ": command not found\n"
#define WAIT_ERROR_MSG "Error: wait failed\n"
#define CLOCK_ERROR_MSG "Error: clock_gettime failed\n"
#define TOO_MANY_ARGS_MSG "Error: too many arguments\n"
#define SPACE_CHAR ' '
#define TAB_CHAR '\t'
#define NEWLINE_CHAR '\n'
#define MAX_MSG_LEN 256
#define COMMAND_SIZE 128
#define PROMPT_SIZE 64
#define MAX_ARGS 32
#define MS_PER_SEC 1000
#define NS_PER_MS 1000000

ssize_t write_to_fd(int fd, const char *str)
{
    return write(fd, str, strnlen(str, MAX_MSG_LEN));
}

void write_string(const char *str)
{
    if (write_to_fd(STDOUT_FILENO, str) == -1) {
        write_to_fd(STDERR_FILENO, WRITE_ERROR_MSG);
        exit(EXIT_FAILURE);
    }
}

ssize_t read_command(char *command, size_t size)
{
    ssize_t bytes_read = read(STDIN_FILENO, command, size - 1);

    if (bytes_read == -1) {
        write_to_fd(STDERR_FILENO, READ_ERROR_MSG);
        return bytes_read;
    }
    command[bytes_read] = '\0';
    if (bytes_read > 0 && command[bytes_read - 1] == '\n') {
        command[bytes_read - 1] = '\0';
    }
    return bytes_read;
}

bool is_exit_command(const char *command)
{
    return strncmp(command, EXIT_COMMAND, sizeof(EXIT_COMMAND)) == 0;
}

bool is_separator(char c)
{
    return c == SPACE_CHAR || c == TAB_CHAR || c == NEWLINE_CHAR;
}

/* Split the line in place: separators become '\0' and argv points to each word */
int parse_arguments(char *command, char **argv, int max_args)
{
    int argc = 0;
    char *cursor = command;

    while (*cursor != '\0') {
        while (is_separator(*cursor)) {
            *cursor = '\0';
            cursor++;
        }
        if (*cursor == '\0') {
            break;
        }
        if (argc == max_args - 1) {
            write_to_fd(STDERR_FILENO, TOO_MANY_ARGS_MSG);
            return 0;
        }
        argv[argc] = cursor;
        argc++;
        while (!is_separator(*cursor) && *cursor != '\0') {
            cursor++;
        }
    }
    argv[argc] = NULL;
    return argc;
}

bool get_time(struct timespec *time)
{
    /* MONOTONIC clock never jumps backwards (NTP sync, manual time change),
       unlike CLOCK_REALTIME, so it is the right choice to measure a duration */
    if (clock_gettime(CLOCK_MONOTONIC, time) == -1) {
        write_to_fd(STDERR_FILENO, CLOCK_ERROR_MSG);
        return false;
    }
    return true;
}

long elapsed_ms(const struct timespec *start, const struct timespec *end)
{
    return (end->tv_sec - start->tv_sec) * MS_PER_SEC
           + (end->tv_nsec - start->tv_nsec) / NS_PER_MS;
}

bool execute_command(char **argv, int *status, long *duration_ms)
{
    struct timespec start;
    struct timespec end;
    pid_t pid;

    if (!get_time(&start)) {
        return false;
    }
    pid = fork();
    if (pid == -1) {
        write_to_fd(STDERR_FILENO, FORK_ERROR_MSG);
        return false;
    }
    if (pid == 0) {
        execvp(argv[0], argv);
        write_to_fd(STDERR_FILENO, argv[0]);
        write_to_fd(STDERR_FILENO, EXEC_ERROR_MSG);
        exit(EXIT_FAILURE);
    }
    if (wait(status) == -1) {
        write_to_fd(STDERR_FILENO, WAIT_ERROR_MSG);
        return false;
    }
    if (!get_time(&end)) {
        return false;
    }
    *duration_ms = elapsed_ms(&start, &end);
    return true;
}

void build_prompt(char *prompt, size_t size, bool has_status, int status, long duration_ms)
{
    if (!has_status) {
        strncpy(prompt, PROMPT, size - 1);
        prompt[size - 1] = '\0';
    } else if (WIFEXITED(status)) {
        snprintf(prompt, size, PROMPT_EXIT_FORMAT, WEXITSTATUS(status), duration_ms);
    } else if (WIFSIGNALED(status)) {
        snprintf(prompt, size, PROMPT_SIGNAL_FORMAT, WTERMSIG(status), duration_ms);
    }
}

int main(void)
{
    char command[COMMAND_SIZE];
    char prompt[PROMPT_SIZE];
    char *argv[MAX_ARGS];
    ssize_t bytes_read;
    int status = 0;
    long duration_ms = 0;
    bool has_status = false;

    write_string(WELCOME_MSG);
    while (1) {
        build_prompt(prompt, sizeof(prompt), has_status, status, duration_ms);
        write_string(prompt);
        bytes_read = read_command(command, sizeof(command));
        if (bytes_read == -1) {
            return EXIT_FAILURE;
        }
        if (bytes_read == 0) {
            write_string(NEWLINE);
            break;
        }
        if (parse_arguments(command, argv, MAX_ARGS) == 0) {
            continue;
        }
        if (is_exit_command(argv[0])) {
            break;
        }
        has_status = execute_command(argv, &status, &duration_ms);
    }
    write_string(BYE_MSG);
    return EXIT_SUCCESS;
}
