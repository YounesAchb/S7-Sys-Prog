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
- **Safe string handling:** bounded `strn...` functions from `<string.h>` (`strnlen`, `strncmp`, `strncpy`, etc.).
- **Code quality:** codebase, identifiers, and comments entirely in English, named constants via `#define` (no magic numbers), modular function decomposition (DRY), and systematic error checking on system calls.
- **Repository structure:** one standalone source file per question (`q1_enseash.c`, `q2_enseash.c`, ...).

---

## 2. Development Environment, Build and Execution

### Remote Linux Workflow (VS Code + SSH)
To ensure full POSIX/Linux compatibility while keeping a comfortable editing environment:
1. An **SSH server** was enabled inside an **Ubuntu virtual machine** (QEMU).
2. The host Mac's **SSH public key** was registered on the VM to allow automatic, passwordless authentication.
3. Development is performed locally in **VS Code (Remote - SSH)** on macOS, while all compilation and execution take place natively inside the Linux VM as required for the lab.

### Build and Run
Each question has its own source file and compiles cleanly with warning flags enabled (`-Wall -Wextra`):

```bash
gcc -Wall -Wextra -o enseash q<N>_enseash.c
./enseash
```

---

## 3. Progress Checklist

- [x] **Q1** — Welcome message and simple prompt
- [x] **Q2** — REPL loop and simple command execution
- [x] **Q3** — Shell exit handling (`exit` and `Ctrl+D`)
- [x] **Q4** — Display return code or signal in the prompt
- [x] **Q5** — Execution time measurement (`clock_gettime`)
- [x] **Q6** — Complex command execution with arguments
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
![Q1 console output](images/q1_console.jpeg)
*(Compiles with zero warnings under `gcc -Wall -Wextra`.)*

---

### Question 2 — REPL Loop and Simple Command Execution (`q2_enseash.c`)

**Objective:** Read a simple command (without arguments) entered by the user, execute it in a child process, and return to the prompt in a continuous loop (*Read-Eval-Print Loop*).

**Implementation choices and system calls:**
- **Command reading (`read_command`):** Reads user input from `STDIN_FILENO` using `read()` (bounded to `COMMAND_SIZE - 1` bytes to reserve space for the null terminator), appends `'\0'`, and strips the trailing newline `'\n'`.
- **Process creation and execution (`execute_command`):**
  - Calls `fork()` to spawn a child process.
  - In the child process (`pid == 0`), calls `execlp(command, command, (char *)NULL)` so the system automatically resolves the binary using the `PATH` environment variable. If `execlp()` fails (e.g., invalid command), an error message (`EXEC_ERROR_MSG`) is written to `STDERR_FILENO` and the child terminates immediately with `EXIT_FAILURE` to avoid spawning a duplicate shell.
  - In the parent process, waits synchronously for the child to finish using `wait(&status)`.
- **REPL loop (`main`):** Repeatedly displays `PROMPT`, reads input (exiting the loop on EOF or read error), ignores empty lines checked via `strnlen(command, sizeof(command)) == 0`, and delegates execution to `execute_command()`.
- **System call error handling:** Every system call (`write`, `read`, `fork`, `execlp`, `wait`) is checked for failure (`-1`), reporting dedicated error constants (`READ_ERROR_MSG`, `FORK_ERROR_MSG`, `EXEC_ERROR_MSG`, `WAIT_ERROR_MSG`) on `STDERR_FILENO`.

**Test and console output:**
![Q2 console output](images/q2_console.jpeg)
*(Verified with valid commands `date` and `ls`, as well as an invalid command `zdzqvds` returning cleanly to the prompt without crashing. Compiles with zero warnings under `gcc -Wall -Wextra`.)*

---

### Question 3 — Shell Exit Handling (`q3_enseash.c`)

**Objective:** Cleanly terminate the shell with a goodbye message (`Bye bye...`) when the user types `exit` or triggers an End-Of-File signal (`Ctrl+D`).

**Implementation choices and system calls:**
- **Built-in `exit` detection (`is_exit_command`):** Compares the input against `EXIT_COMMAND` (`"exit"`) using `strncmp(command, EXIT_COMMAND, sizeof(EXIT_COMMAND)) == 0`. Using `sizeof(EXIT_COMMAND)` (which includes the trailing `'\0'`) guarantees an exact match and avoids false positives on commands starting with `"exit"`.
- **EOF (`Ctrl+D`) handling:** In the REPL loop, `read_command()` returns `0` when `read()` reaches EOF. The shell outputs `NEWLINE` (`"\n"`) so the goodbye message starts on a fresh line, then breaks out of the loop.
- **Error vs. clean exit distinction:** If `read_command()` returns `-1`, `main()` returns `EXIT_FAILURE` immediately; on `exit` or EOF, the loop terminates cleanly, displays `BYE_MSG` (`"Bye bye...\n"`), and returns `EXIT_SUCCESS`.

**Test and console output:**

Exit using the `exit` command:
![Q3 exit command](images/q3_exit.jpeg)

Exit using `Ctrl+D` (EOF):
![Q3 Ctrl+D](images/q3_ctrl_d.jpeg)
*(Compiles with zero warnings under `gcc -Wall -Wextra`. Both `exit` and `Ctrl+D` exit cleanly with `Bye bye...` on a new line.)*

---

### Question 4 — Return Code and Signal Display (`q4_enseash.c`)

**Objective:** Display the exit code (`[exit:X]`) or termination signal (`[sign:Y]`) of the previously executed command inside the prompt.

**Implementation choices and system calls:**
- **Status retrieval (`execute_command`):** Updated to take an `int *status` pointer populated by `wait(status)` and return `true` on success (`false` if `fork()` or `wait()` fails). The `has_status` boolean flag in `main()` ensures the initial prompt remains `enseash % ` before any command has been run.
- **Dynamic prompt formatting (`build_prompt`):**
  - When no command has run yet (`!has_status`), copies `PROMPT` safely using `strncpy()` with explicit null-termination.
  - When the child terminates normally (`WIFEXITED(status)`), formats `enseash [exit:%d] % ` using `WEXITSTATUS(status)` via bounded `snprintf()`.
  - When the child is killed by a signal (`WIFSIGNALED(status)`), formats `enseash [sign:%d] % ` using `WTERMSIG(status)` via `snprintf()`.
  - Output still relies strictly on `write()` (`write_string(prompt)`), avoiding `printf()`.

**Test and console output:**

Normal exit codes (`WIFEXITED` — `date` returning `0`, `false` returning `1`, and an invalid command exiting with `EXIT_FAILURE`):
![Q4 exit codes](images/q4_exit_codes.jpeg)

Signal termination (`WIFSIGNALED` — launching `yes` inside `enseash`, then sending `SIGKILL` (`9`) from a second terminal):

Terminal 2:
![Q4 pkill from terminal 2](images/q4_pkill_terminal2.jpeg)

Terminal 1 (`enseash`):
![Q4 signal in terminal 1](images/q4_signal_terminal1.jpeg)
*(After `yes` was terminated by `SIGKILL`, `wait()` unblocked in `enseash`, `WIFSIGNALED(status)` evaluated to true, and the prompt displayed `enseash [sign:9] % `. Compiles with zero warnings under `gcc -Wall -Wextra`.)*

---

### Question 5 — Execution Time Measurement (`q5_enseash.c`)

**Objective:** Measure the execution time of each command using `clock_gettime()` and display it in milliseconds inside the prompt alongside the exit code or termination signal.

**Implementation choices and system calls:**
- **Monotonic clock (`get_time`):** Uses `clock_gettime(CLOCK_MONOTONIC, time)` instead of `CLOCK_REALTIME` so that measurements are immune to system clock adjustments. The return value is checked for `-1`, reporting `CLOCK_ERROR_MSG` on `STDERR_FILENO` if the system call fails.
- **Duration calculation (`elapsed_ms`):** Computes the elapsed time in milliseconds from the `struct timespec` timestamps (`tv_sec` and `tv_nsec`) using named constants `MS_PER_SEC` (`1000`) and `NS_PER_MS` (`1000000`).
- **Execution instrumentation (`execute_command`):** Captures the `start` timestamp right before `fork()`, waits for the child process to complete with `wait(status)`, captures the `end` timestamp immediately after, and stores the computed duration in `*duration_ms`.
- **Prompt formatting (`build_prompt`):** Formats `enseash [exit:%d|%ldms] % ` or `enseash [sign:%d|%ldms] % ` via `snprintf()` using `PROMPT_EXIT_FORMAT` and `PROMPT_SIGNAL_FORMAT`.

**Test and console output:**

Normal termination (`cat` stopped with `Ctrl+D` after ~3.18 s) followed by signal termination (`cat` killed with `SIGKILL` (`9`) from a second terminal after ~8.19 s):
![Q5 exit with time](images/q5_exit_time.jpeg)

![Q5 signal with time](images/q5_signal_time.jpeg)
*(Compiles with zero warnings under `gcc -Wall -Wextra`. Both `[exit:code|time]` and `[sign:sig|time]` formats accurately reflect the termination mode and elapsed time in milliseconds.)*

---

### Question 6 — Complex Command Execution with Arguments (`q6_enseash.c`)

**Objective:** Parse user input into a command and its arguments (tokenization) and execute commands with arbitrary options using `execvp()`.

**Implementation choices and system calls:**
- **In-place argument tokenizer (`parse_arguments` & `is_separator`):** Splits the input buffer on whitespace characters defined as named constants (`SPACE_CHAR`, `TAB_CHAR`, `NEWLINE_CHAR`) without using `strtok()` or dynamic memory allocation. Separators are overwritten in place with `'\0'` so each entry of `argv` points directly into `command`, and the array is terminated by `NULL`.
- **Bounds protection:** Enforces the `MAX_ARGS` (`32`) limit (reserving the last slot for `NULL`); exceeding it prints `TOO_MANY_ARGS_MSG` to `STDERR_FILENO` and safely skips execution. Lines containing only whitespace return `argc == 0` and are ignored cleanly.
- **Execution with arguments (`execute_command`):** Switches from `execlp()` to `execvp(argv[0], argv)`, passing the full argument vector while keeping automatic `PATH` resolution.
- **Improved `exit` handling:** `is_exit_command(argv[0])` now runs after tokenization, so `exit` is recognized even with leading or trailing spaces.

**Test and console output:**

Directory listing with option (`ls -l`):
![Q6 ls -l](images/q6_ls_l.jpeg)

Commands with arguments (`fortune -s` and `hostname -i`):
![Q6 fortune and hostname](images/q6_fortune_hostname.jpeg)
*(Compiles with zero warnings under `gcc -Wall -Wextra`. Multi-argument commands execute properly via `execvp()` with accurate exit status and timing.)*

### Question 7 — Input and Output Redirections (`q7_enseash.c`)

**Objective:** Support standard input (`<`) and standard output (`>`) file redirections while preserving argument parsing, exit status reporting, and execution time measurement.

**Implementation choices and system calls:**
- **Redirection data structure (`redirections_t`):** Stores optional `input_file` and `output_file` paths extracted from the command line, keeping function signatures clean and readable.
- **In-place redirection extraction (`extract_redirections` & `is_word`):** Scans `argv` using `strncmp()` (via `is_word()`) for `REDIRECT_INPUT` (`"<"`) and `REDIRECT_OUTPUT` (`">"`). Matched operators and their target filenames are stored in `redirections_t` and stripped in place from `argv` so only the executable and its arguments remain for `execvp()`. Missing filenames (`MISSING_FILE_MSG`) and commands without an executable (`MISSING_COMMAND_MSG`) are detected and reported on `STDERR_FILENO`.
- **Factorized descriptor redirection (`redirect_fd` & `apply_redirections`):**
  - A single reusable helper `redirect_fd(const char *path, int flags, int target_fd)` handles both `<` (`INPUT_FLAGS = O_RDONLY` onto `STDIN_FILENO`) and `>` (`OUTPUT_FLAGS = O_WRONLY | O_CREAT | O_TRUNC` with `OUTPUT_PERMISSIONS = 0644` onto `STDOUT_FILENO`), avoiding code duplication (DRY).
  - Opens the target file with `open()`, duplicates the descriptor onto `target_fd` using `dup2()` (skipping duplication if `fd == target_fd`), and closes the temporary descriptor with `close()`.
  - Every system call (`open`, `dup2`, `close`) is verified for `-1`, closing `fd` on `dup2()` failure to avoid descriptor leaks.
- **Child-side isolation (`execute_command`):** `apply_redirections()` runs inside the child process (`pid == 0`) right before `execvp()`, leaving the parent shell's standard input and output streams untouched.

**Test and console output:**

Standard output redirection (`ls > filelist.txt`, then verifying the generated file with `cat filelist.txt`):

![Q7 — Standard output redirection with >](images/q7_stdout.jpeg)

<!-- Uncomment once the input redirection (<) screenshot is added:
Standard input redirection (`wc -l < filelist.txt`):

![Q7 — Standard input redirection with <](images/q7_stdin.jpeg)
-->

*(Compiles with zero warnings under `gcc -Wall -Wextra`. Output redirection creates `filelist.txt` cleanly and returns `[exit:0|2ms]`.)*
