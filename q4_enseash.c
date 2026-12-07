#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
#include <sys/types.h>
#include <sys/wait.h>

#define WELCOME_MSG "Welcome to ENSEA Tiny Shell.\nType 'exit' to quit.\n"
#define PROMPT "enseash % "
#define PROMPT_EXIT_FORMAT "enseash [exit:%d] %% "
#define PROMPT_SIGNAL_FORMAT "enseash [sign:%d] %% "
#define BYE_MSG "Bye bye...\n"
#define NEWLINE "\n"
#define EXIT_COMMAND "exit"
#define WRITE_ERROR_MSG "Error: write failed\n"
#define READ_ERROR_MSG "Error: read failed\n"
#define FORK_ERROR_MSG "Error: fork failed\n"
#define EXEC_ERROR_MSG "Error: command not found\n"
#define WAIT_ERROR_MSG "Error: wait failed\n"
#define MAX_MSG_LEN 256
#define COMMAND_SIZE 128
#define PROMPT_SIZE 64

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

bool execute_command(const char *command, int *status)
{
    pid_t pid = fork();

    if (pid == -1) {
        write_to_fd(STDERR_FILENO, FORK_ERROR_MSG);
        return false;
    }
    if (pid == 0) {
        execlp(command, command, (char *)NULL);
        write_to_fd(STDERR_FILENO, EXEC_ERROR_MSG);
        exit(EXIT_FAILURE);
    }
    if (wait(status) == -1) {
        write_to_fd(STDERR_FILENO, WAIT_ERROR_MSG);
        return false;
    }
    return true;
}

void build_prompt(char *prompt, size_t size, bool has_status, int status)
{
    if (!has_status) {
        strncpy(prompt, PROMPT, size - 1);
        prompt[size - 1] = '\0';
    } else if (WIFEXITED(status)) {
        snprintf(prompt, size, PROMPT_EXIT_FORMAT, WEXITSTATUS(status));
    } else if (WIFSIGNALED(status)) {
        snprintf(prompt, size, PROMPT_SIGNAL_FORMAT, WTERMSIG(status));
    }
}

int main(void)
{
    char command[COMMAND_SIZE];
    char prompt[PROMPT_SIZE];
    ssize_t bytes_read;
    int status = 0;
    bool has_status = false;

    write_string(WELCOME_MSG);
    while (1) {
        build_prompt(prompt, sizeof(prompt), has_status, status);
        write_string(prompt);
        bytes_read = read_command(command, sizeof(command));
        if (bytes_read == -1) {
            return EXIT_FAILURE;
        }
        if (bytes_read == 0) {
            write_string(NEWLINE);
            break;
        }
        if (is_exit_command(command)) {
            break;
        }
        if (strnlen(command, sizeof(command)) == 0) {
            continue;
        }
        has_status = execute_command(command, &status);
    }
    write_string(BYE_MSG);
    return EXIT_SUCCESS;
}
