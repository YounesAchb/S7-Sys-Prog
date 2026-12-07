#include <unistd.h>
#include <string.h>

#define WELCOME_MSG "Welcome to ENSEA Tiny Shell.\nType 'exit' to quit.\n"
#define PROMPT "enseash % "
#define MAX_MSG_LEN 256

void write_string(const char *str)
{
    write(STDOUT_FILENO, str, strnlen(str, MAX_MSG_LEN));
}

int main(void)
{
    write_string(WELCOME_MSG);
    write_string(PROMPT);
    return 0;
}
