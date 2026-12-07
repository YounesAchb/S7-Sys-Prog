#include <unistd.h>
#include <string.h>
#include <stdlib.h>

#define WELCOME_MSG "Welcome to ENSEA Tiny Shell.\nType 'exit' to quit.\n"
#define PROMPT "enseash % "
#define WRITE_ERROR_MSG "Error: write failed\n"
#define MAX_MSG_LEN 256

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

int main(void)
{
    write_string(WELCOME_MSG);
    write_string(PROMPT);
    return EXIT_SUCCESS;
}
