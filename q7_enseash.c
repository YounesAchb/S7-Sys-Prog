#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
#include <time.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>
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
#define EXEC_ERROR_MSG "Error: command not found\n"
#define WAIT_ERROR_MSG "Error: wait failed\n"
#define CLOCK_ERROR_MSG "Error: clock_gettime failed\n"
#define TOO_MANY_ARGS_MSG "Error: too many arguments\n"
#define MISSING_FILE_MSG "Error: missing file name after redirection\n"
#define MISSING_COMMAND_MSG "Error: missing command\n"
#define OPEN_ERROR_MSG "Error: cannot open file\n"
#define DUP2_ERROR_MSG "Error: dup2 failed\n"
#define CLOSE_ERROR_MSG "Error: close failed\n"
#define REDIRECT_INPUT "<"
#define REDIRECT_OUTPUT ">"
#define INPUT_FLAGS O_RDONLY
#define OUTPUT_FLAGS (O_WRONLY | O_CREAT | O_TRUNC)
#define OUTPUT_PERMISSIONS (S_IRUSR | S_IWUSR | S_IRGRP | S_IROTH)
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

typedef struct {
    char *input_file;
    char *output_file;
} redirections_t;

bool is_word(const char *word, const char *expected)
{
    return strncmp(word, expected, MAX_MSG_LEN) == 0;
}

/* Remove "<" / ">" and their file names from argv, keeping only the command words */
bool extract_redirections(char **argv, redirections_t *redirections)
{
    int read_index = 0;
    int write_index = 0;

    redirections->input_file = NULL;
    redirections->output_file = NULL;
    while (argv[read_index] != NULL) {
        if (is_word(argv[read_index], REDIRECT_INPUT) || is_word(argv[read_index], REDIRECT_OUTPUT)) {
            if (argv[read_index + 1] == NULL) {
                write_to_fd(STDERR_FILENO, MISSING_FILE_MSG);
                return false;
            }
            if (is_word(argv[read_index], REDIRECT_INPUT)) {
                redirections->input_file = argv[read_index + 1];
            } else {
                redirections->output_file = argv[read_index + 1];
            }
            read_index += 2;
        } else {
            argv[write_index] = argv[read_index];
            write_index++;
            read_index++;
        }
    }
    argv[write_index] = NULL;
    if (write_index == 0) {
        write_to_fd(STDERR_FILENO, MISSING_COMMAND_MSG);
        return false;
    }
    return true;
}

/* Open path and make target_fd (stdin or stdout) point to it; inherited across exec */
bool redirect_fd(const char *path, int flags, int target_fd)
{
    int fd = open(path, flags, OUTPUT_PERMISSIONS);

    if (fd == -1) {
        write_to_fd(STDERR_FILENO, OPEN_ERROR_MSG);
        return false;
    }
    if (fd == target_fd) {
        return true;
    }
    if (dup2(fd, target_fd) == -1) {
        write_to_fd(STDERR_FILENO, DUP2_ERROR_MSG);
        close(fd);
        return false;
    }
    if (close(fd) == -1) {
        write_to_fd(STDERR_FILENO, CLOSE_ERROR_MSG);
        return false;
    }
    return true;
}

bool apply_redirections(const redirections_t *redirections)
{
    if (redirections->input_file != NULL
        && !redirect_fd(redirections->input_file, INPUT_FLAGS, STDIN_FILENO)) {
        return false;
    }
    if (redirections->output_file != NULL
        && !redirect_fd(redirections->output_file, OUTPUT_FLAGS, STDOUT_FILENO)) {
        return false;
    }
    return true;
}

bool execute_command(char **argv, const redirections_t *redirections, int *status, long *duration_ms)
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
        if (!apply_redirections(redirections)) {
            exit(EXIT_FAILURE);
        }
        execvp(argv[0], argv);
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
    redirections_t redirections;
    ssize_t bytes_read;
    int status = 0;
    long duration_ms = 0;
    bool has_status = false;

    write_string(WELCOME_MSG);
    while (true) {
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
        if (!extract_redirections(argv, &redirections)) {
            continue;
        }
        has_status = execute_command(argv, &redirections, &status, &duration_ms);
    }
    write_string(BYE_MSG);
    return EXIT_SUCCESS;
}
