# EnseaSH — Tiny Shell in C

**Course:** System Programming — 2nd Year, Computer Science Major (ENSEA)  
**Instructors:** C. Barès, N. Papazoglou  
**Authors:** Thomas Couderc & Younes Achbad

---

## 1. Overview and Objectives

This repository contains the progressive implementation of **`enseash`**, a micro-shell written in C for the System Programming synthesis lab. Its goal is to execute user commands, display their termination status (exit code or signal) along with their execution time, and support command arguments, I/O redirections, pipes, and background processes.

### Technical Constraints
- **Low-level system calls only:** `read()`, `write()`, `fork()`, `exec*()`, `wait*()`, `open()`, `dup2()`, `pipe()`, etc.
- **Forbidden functions:** no `printf()` (to avoid buffering conflicts with low-level `read`/`write`) and no `system()`.
- **Safe string handling:** bounded `strn...` functions from `<string.h>` (`strnlen`, `strncmp`, etc.).
- **Code quality:** codebase, identifiers, and comments entirely in English, named constants via `#define` (no magic numbers), modular function decomposition (DRY), and systematic error checking on system calls.
- **Repository structure:** one standalone source file per question (`q1_enseash.c`, `q2_enseash.c`, ...).

---

## 2. Build and Execution

Each question has its own source file and compiles cleanly with warning flags enabled (`-Wall -Wextra`):

```bash
gcc -Wall -Wextra -o enseash q1_enseash.c
./enseash
```

---

## 3. Progress Checklist

- [x] **Q1** — Welcome message and simple prompt
- [x] **Q2** — REPL loop and simple command execution
- [x] **Q3** — Shell exit handling (`exit` and `Ctrl+D`)
- [ ] **Q4** — Display return code or signal in the prompt
- [ ] **Q5** — Execution time measurement (`clock_gettime`)
- [ ] **Q6** — Complex command execution with arguments
- [ ] **Q7** — Input/output redirections (`<` and `>`)
- [ ] **Q8** — Pipe redirection (`|`)
- [ ] **Q9** — Background process execution (`&`)

---

## 4. Implementation Details

### Question 1 — Welcome Message and Simple Prompt (`q1_enseash.c`)

**Objective:** Display a welcome banner upon launching the shell, followed by the `enseash % ` prompt.

**Implementation choices and system calls:**
- **Low-level I/O:** Output is handled directly via the `write()` system call rather than `printf()`, avoiding standard library buffering issues.
- **Modularity and factorization (DRY):**
  - `write_to_fd(int fd, const char *str)` wraps `write()` for a given file descriptor (`STDOUT_FILENO` or `STDERR_FILENO`) and computes the string length safely using `strnlen(str, MAX_MSG_LEN)`.
  - `write_string(const char *str)` builds on `write_to_fd()` to print to standard output while centralizing error handling.
- **Error handling and constants:** The return value of `write()` is systematically checked; on failure (`-1`), an error message (`WRITE_ERROR_MSG`) is written to `STDERR_FILENO` and the process exits with `EXIT_FAILURE`. All fixed strings and limits are declared with `#define` (`WELCOME_MSG`, `PROMPT`, `WRITE_ERROR_MSG`, `MAX_MSG_LEN`), and `main()` returns `EXIT_SUCCESS`.

**Test and console output:**
```text
$ gcc -Wall -Wextra -o enseash q1_enseash.c && ./enseash
Welcome to ENSEA Tiny Shell.
Type 'exit' to quit.
enseash % 
```
*(Compiles with zero warnings under `gcc -Wall -Wextra`.)*

---

### Question 2 — REPL Loop and Simple Command Execution (`q2_enseash.c`)

**Objective:** Read a simple command (without arguments) entered by the user, execute it in a child process, and return to the prompt in a continuous loop (*Read-Eval-Print Loop*).

**Implementation choices and system calls:**
- **Command reading (`read_command`):** Reads user input from `STDIN_FILENO` using `read()` (bounded to `COMMAND_SIZE - 1` bytes to reserve space for the null terminator), appends `'\0'`, and strips the trailing newline `'\n'`.
- **Process creation and execution (`execute_command`):**
  - Calls `fork()` to spawn a child process.
  - In the child process (`pid == 0`), calls `execlp(command, command, (char *)NULL)` so the system automatically resolves the binary using the `PATH` environment variable. If `execlp()` fails (e.g. invalid command), an error message (`EXEC_ERROR_MSG`) is written to `STDERR_FILENO` and the child terminates immediately with `EXIT_FAILURE` to avoid spawning a duplicate shell.
  - In the parent process, waits synchronously for the child to finish using `wait(&status)`.
- **REPL loop (`main`):** Repeatedly displays `PROMPT`, reads input (exiting the loop on EOF or read error), ignores empty lines checked via `strnlen(command, sizeof(command)) == 0`, and delegates execution to `execute_command()`.
- **System call error handling:** Every system call (`write`, `read`, `fork`, `execlp`, `wait`) is checked for failure (`-1`), reporting dedicated error constants (`READ_ERROR_MSG`, `FORK_ERROR_MSG`, `EXEC_ERROR_MSG`, `WAIT_ERROR_MSG`) on `STDERR_FILENO`.

**Test and console output:**
```text
$ gcc -Wall -Wextra -o enseash q2_enseash.c && ./enseash
Welcome to ENSEA Tiny Shell.
Type 'exit' to quit.
enseash % date
lun. 07 déc. 2026 09:28:50 CET
enseash % ls
enseash  q1_enseash.c  q2_enseash.c
enseash % zdzqvds
Error: command not found
enseash %

### Question 3 — Shell Exit Handling (`q3_enseash.c`)

**Objective:** Cleanly terminate the shell with a goodbye message (`Bye bye...`) when the user types `exit` or triggers an End-Of-File signal (`Ctrl+D`).

**Implementation choices and system calls:**
- **Built-in `exit` detection (`is_exit_command`):** Compares the input against `EXIT_COMMAND` (`"exit"`) using `strncmp(command, EXIT_COMMAND, sizeof(EXIT_COMMAND)) == 0`. Using `sizeof(EXIT_COMMAND)` (which includes the trailing `'\0'`) guarantees an exact match and avoids false positives on commands starting with `"exit"`.
- **EOF (`Ctrl+D`) handling:** In the REPL loop, `read_command()` returns `0` when `read()` reaches EOF. The shell outputs `NEWLINE` (`"\n"`) so the goodbye message starts on a fresh line, then breaks out of the loop.
- **Error vs. clean exit distinction:** If `read_command()` returns `-1`, `main()` returns `EXIT_FAILURE` immediately; on `exit` or EOF, the loop terminates cleanly, displays `BYE_MSG` (`"Bye bye...\n"`), and returns `EXIT_SUCCESS`.

**Test and console output:**

Exit using the `exit` command:
```text
$ gcc -Wall -Wextra -o enseash q3_enseash.c && ./enseash
Welcome to ENSEA Tiny Shell.
Type 'exit' to quit.
enseash % exit
Bye bye...
