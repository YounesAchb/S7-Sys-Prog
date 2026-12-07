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
- [ ] **Q2** — REPL loop and simple command execution
- [ ] **Q3** — Shell exit handling (`exit` and `Ctrl+D`)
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

*(Work in progress...)*
