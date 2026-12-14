# EnseaSH — Tiny Shell in C

**Course:** System Programming — 2nd Year, Computer Science Major (ENSEA)  
**Instructors:** C. Barès, N. Papazoglou  
**Authors:** Thomas Couderc & Younes Achbad

---

## 1. Overview and Objectives

This repository is our report for the System Programming synthesis lab ("Ensea in the Shell"). The goal is to write **`enseash`**, a small shell in C that launches the commands typed by the user and shows how each one ended (exit code or signal) and how long it ran. The later questions add arguments, I/O redirections, pipes and background processes.

We built the shell step by step: each question has its own source file, which starts as a copy of the previous one. This makes it easy to see what changed from one question to the next.

### Constraints from the lab
- **Only low-level system calls:** `read()`, `write()`, `fork()`, `exec*()`, `wait*()`, `open()`, `dup2()`, `pipe()`... In other words, we talk to the kernel directly through the system call interface seen in class instead of going through the high-level stdio layer.
- **No `printf()` and no `system()`:** `printf()` is buffered by the C library, so mixing it with raw `read`/`write` can print things in the wrong order. `system()` would launch a real shell for us, which defeats the purpose of the lab.
- **Bounded string functions only:** we always use the `strn...` functions from `<string.h>` (`strnlen`, `strncmp`, `strncpy`, ...) so we never read or write past the end of a buffer.
- **Code quality:** everything is in English (names and comments), there are no magic numbers (every constant is a `#define`), the code is split into small functions with clear names, and the return value of every system call is checked.
- **One file per question:** `q1_enseash.c`, `q2_enseash.c`, ...

---

## 2. Development Environment, Build and Execution

### Working on Linux from a Mac (VS Code + SSH)
The shell has to run on Linux (POSIX), but we wanted to keep our usual editor. Our setup:
1. An **Ubuntu virtual machine** running in QEMU, with an **SSH server** enabled.
2. The Mac's **SSH public key** added to the VM, so we can log in without typing a password each time.
3. **VS Code (Remote - SSH)** on the Mac to edit the files. Compiling and running everything happens inside the Linux VM, as required by the lab.

### Build and Run
Each question compiles on its own. We always compile with warnings enabled (`-Wall -Wextra`) and made sure every version builds without any warning:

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

**Goal:** when the shell starts, print a welcome message and then the `enseash % ` prompt.

**What we did:**
- **Writing with `write()`:** since `printf()` is not allowed, all output goes through the `write()` system call on file descriptor 1 (`STDOUT_FILENO`). As seen in class, every process starts with descriptors 0, 1 and 2 already open (stdin, stdout, stderr), so we can use them directly.
- **Two small helper functions** so we don't repeat the same code everywhere:
  - `write_to_fd(int fd, const char *str)` calls `write()` on any descriptor (`STDOUT_FILENO` or `STDERR_FILENO`). It gets the length of the string with `strnlen(str, MAX_MSG_LEN)`, so a string without a final `'\0'` can't make it read too far.
  - `write_string(const char *str)` uses `write_to_fd()` to print on the standard output, so error handling is done in one place.
- **Errors and constants:** if `write()` returns `-1`, we print `WRITE_ERROR_MSG` on `STDERR_FILENO` and stop with `EXIT_FAILURE`. All the fixed strings and sizes are `#define`s (`WELCOME_MSG`, `PROMPT`, `WRITE_ERROR_MSG`, `MAX_MSG_LEN`), and `main()` returns `EXIT_SUCCESS`.

**Test and console output:**
![Q1 console output](images/q1_console.jpeg)
*(No warnings with `gcc -Wall -Wextra`.)*

---

### Question 2 — REPL Loop and Simple Command Execution (`q2_enseash.c`)

**Goal:** read a command typed by the user (without arguments for now), run it in a child process, then show the prompt again and wait for the next command. This is the *Read-Eval-Print Loop* (REPL).

**What we did:**
- **Reading the command (`read_command`):** we read from `STDIN_FILENO` with `read()`, asking for at most `COMMAND_SIZE - 1` bytes to keep one byte free for the `'\0'`. Then we add the `'\0'` and remove the `'\n'` at the end, which comes from the user pressing Enter.
- **Running the command (`execute_command`):** we use the fork/exec pattern seen in class:
  - `fork()` clones the shell. It returns `0` in the child and the child's PID in the father.
  - The child calls `execlp(command, command, (char *)NULL)`. This replaces the child's code with the requested program, and the `p` in `execlp` means the program is looked up in the `PATH` environment variable, so the user can type `ls` instead of `/bin/ls`. If `execlp()` fails (for example the command doesn't exist), the child prints `EXEC_ERROR_MSG` on `STDERR_FILENO` and exits right away with `EXIT_FAILURE`. This exit is important: without it, the failed child would keep running the shell loop and we would end up with two shells reading the same terminal.
  - The father waits for the child with `wait(&status)`. Besides synchronizing the two processes, this lets the kernel clean up the finished child, so it doesn't stay a zombie.
- **The loop (`main`):** print `PROMPT`, read a line (and leave the loop on end of file or on a read error), skip empty lines (`strnlen(command, sizeof(command)) == 0`), and run the command with `execute_command()`.
- **Error checking:** we check every system call (`write`, `read`, `fork`, `execlp`, `wait`) for `-1`, and print a specific message on `STDERR_FILENO` for each case (`READ_ERROR_MSG`, `FORK_ERROR_MSG`, `EXEC_ERROR_MSG`, `WAIT_ERROR_MSG`).

**Test and console output:**
![Q2 console output](images/q2_console.jpeg)
*(We tested two valid commands, `date` and `ls`, and an invalid one, `zdzqvds`. The invalid command just prints an error and the shell goes back to the prompt without crashing. No warnings with `gcc -Wall -Wextra`.)*

---

### Question 3 — Shell Exit Handling (`q3_enseash.c`)

**Goal:** leave the shell properly, with a `Bye bye...` message, when the user types `exit` or presses `Ctrl+D` (end of file).

**What we did:**
- **Detecting `exit` (`is_exit_command`):** `exit` can't be run like the other commands: if it ran in a child process, only the child would stop, not the shell. So the shell has to check for it itself, before any `fork()`. We compare the input with `EXIT_COMMAND` (`"exit"`) using `strncmp(command, EXIT_COMMAND, sizeof(EXIT_COMMAND)) == 0`. Since `sizeof(EXIT_COMMAND)` counts the final `'\0'`, the comparison only succeeds for exactly `exit`, and not for a command like `exitfoo`.
- **Handling `Ctrl+D`:** pressing `Ctrl+D` on an empty line makes `read()` return `0` (end of file). In that case `read_command()` returns `0`, the shell prints a `NEWLINE` (`"\n"`) so the goodbye message starts on its own line, and leaves the loop.
- **Error or normal exit:** if `read_command()` returns `-1`, it's a real error and `main()` returns `EXIT_FAILURE` right away. For `exit` or `Ctrl+D`, the loop ends normally, the shell prints `BYE_MSG` (`"Bye bye...\n"`) and returns `EXIT_SUCCESS`.

**Test and console output:**

Exit with the `exit` command:
![Q3 exit command](images/q3_exit.jpeg)

Exit with `Ctrl+D` (end of file):
![Q3 Ctrl+D](images/q3_ctrl_d.jpeg)
*(No warnings with `gcc -Wall -Wextra`. In both cases the shell prints `Bye bye...` on a new line and exits cleanly.)*

---

### Question 4 — Return Code and Signal Display (`q4_enseash.c`)

**Goal:** show in the prompt how the previous command ended: its exit code (`[exit:X]`) or the signal that killed it (`[sign:Y]`).

**What we did:**
- **Getting the status (`execute_command`):** the function now takes an `int *status` pointer, filled by `wait(status)`. It returns `true` if everything went well and `false` if `fork()` or `wait()` failed. In `main()`, a boolean `has_status` remembers whether a command has already run, so the very first prompt is still the plain `enseash % `.
- **Building the prompt (`build_prompt`):** the status filled by `wait()` is not directly the exit code. It's an integer that holds several pieces of information, so we read it with the macros from `<sys/wait.h>`:
  - If no command has run yet (`!has_status`), we copy `PROMPT` with `strncpy()` and add the `'\0'` ourselves.
  - If the child ended normally (`WIFEXITED(status)`), we read its code with `WEXITSTATUS(status)` and write `enseash [exit:%d] % ` with `snprintf()`, which never writes more than the buffer size.
  - If the child was killed by a signal (`WIFSIGNALED(status)`), we read the signal number with `WTERMSIG(status)` and write `enseash [sign:%d] % `.
  - `snprintf()` only builds the string in memory. The actual output is still done with `write()` (`write_string(prompt)`), so we still don't use `printf()`.

**Test and console output:**

Normal exits (`WIFEXITED`): `date` returns `0`, `false` returns `1`, and an unknown command returns `EXIT_FAILURE` (the child calls `exit()` after `execlp()` fails):
![Q4 exit codes](images/q4_exit_codes.jpeg)

Killed by a signal (`WIFSIGNALED`): we start `yes` in `enseash`, then send it `SIGKILL` (signal `9`) from a second terminal:

Terminal 2:
![Q4 pkill from terminal 2](images/q4_pkill_terminal2.jpeg)

Terminal 1 (`enseash`):
![Q4 signal in terminal 1](images/q4_signal_terminal1.jpeg)
*(When `SIGKILL` kills `yes`, the `wait()` call in `enseash` returns, `WIFSIGNALED(status)` is true, and the prompt shows `enseash [sign:9] % `. No warnings with `gcc -Wall -Wextra`.)*

---

### Question 5 — Execution Time Measurement (`q5_enseash.c`)

**Goal:** measure how long each command runs with `clock_gettime()` and show it in milliseconds in the prompt, next to the exit code or signal.

**What we did:**
- **Which clock (`get_time`):** we use `clock_gettime(CLOCK_MONOTONIC, time)` rather than `CLOCK_REALTIME`. The real-time clock can jump if the system time changes (NTP sync, manual change), whereas the monotonic clock only moves forward, which is what we want to measure a duration. If the call returns `-1`, we print `CLOCK_ERROR_MSG` on `STDERR_FILENO`.
- **Computing the duration (`elapsed_ms`):** a `struct timespec` holds seconds (`tv_sec`) and nanoseconds (`tv_nsec`). We convert the difference between the two timestamps to milliseconds using the constants `MS_PER_SEC` (`1000`) and `NS_PER_MS` (`1000000`).
- **Where we measure (`execute_command`):** we take the `start` time just before `fork()`, wait for the child with `wait(status)`, take the `end` time just after, and store the result in `*duration_ms`.
- **Prompt (`build_prompt`):** the prompt becomes `enseash [exit:%d|%ldms] % ` or `enseash [sign:%d|%ldms] % `, built with `snprintf()` from the constants `PROMPT_EXIT_FORMAT` and `PROMPT_SIGNAL_FORMAT`.

**Test and console output:**

First `cat` is stopped with `Ctrl+D` after about 3.18 s (normal exit). Then a second `cat` is killed with `SIGKILL` (`9`) from another terminal after about 8.19 s:
![Q5 exit with time](images/q5_exit_time.jpeg)

![Q5 signal with time](images/q5_signal_time.jpeg)
*(No warnings with `gcc -Wall -Wextra`. Both formats, `[exit:code|time]` and `[sign:sig|time]`, show the right way the command ended and the right time in milliseconds.)*

---

### Question 6 — Complex Command Execution with Arguments (`q6_enseash.c`)

**Goal:** split the line typed by the user into the command and its arguments, and run commands with options using `execvp()`.

**What we did:**
- **Splitting the line in place (`parse_arguments` & `is_separator`):** we cut the line on spaces, tabs and newlines (`SPACE_CHAR`, `TAB_CHAR`, `NEWLINE_CHAR`). We didn't use `strtok()` or `malloc()`: we just replace each separator with a `'\0'` directly in the `command` buffer, so each word becomes its own string, and each `argv[i]` points to the start of a word in that buffer. The array ends with `NULL`, because that's how `exec*()` knows where the arguments stop (the same format as the `char **argv` that `main` receives).
- **Limits:** we accept at most `MAX_ARGS` (`32`) entries, the last one being kept for `NULL`. If there are too many arguments, we print `TOO_MANY_ARGS_MSG` on `STDERR_FILENO` and don't run anything. A line with only spaces gives `argc == 0` and is simply ignored.
- **Running with arguments (`execute_command`):** we switched from `execlp()` to `execvp(argv[0], argv)`. The `v` means the arguments are given as an array instead of a fixed list, and the `p` still means the program is searched in `PATH`.
- **Better `exit` detection:** `is_exit_command(argv[0])` is now called after splitting the line, so `exit` also works with spaces before or after it.

**Test and console output:**

Listing the directory with an option (`ls -l`):
![Q6 ls -l](images/q6_ls_l.jpeg)

Commands with arguments (`fortune -s` and `hostname -i`):
![Q6 fortune and hostname](images/q6_fortune_hostname.jpeg)
*(No warnings with `gcc -Wall -Wextra`. Commands with several arguments run correctly through `execvp()`, and the exit status and time are still displayed correctly.)*

### Question 7 — Input and Output Redirections (`q7_enseash.c`)

**Goal:** handle redirection of the standard input (`<`) and standard output (`>`) to files, while keeping argument parsing, the exit status and the time measurement working.

**What we did:**
- **A structure for the redirections (`redirections_t`):** it holds the optional `input_file` and `output_file` names found on the command line. Passing one structure keeps the function signatures short and readable.
- **Finding the redirections in `argv` (`extract_redirections` & `is_word`):** we go through `argv` and compare each word with `REDIRECT_INPUT` (`"<"`) and `REDIRECT_OUTPUT` (`">"`) using `strncmp()` (through `is_word()`). When we find one, we save the file name that follows it in `redirections_t` and remove both words from `argv`, so `execvp()` only gets the program and its real arguments. If the file name is missing, we print `MISSING_FILE_MSG`, and if there is no command at all, we print `MISSING_COMMAND_MSG`, both on `STDERR_FILENO`.
- **Redirecting a descriptor (`redirect_fd` & `apply_redirections`):** this relies on the file descriptor table seen in class. Redirecting stdout just means making entry 1 of the table point to a file instead of the terminal.
  - One function, `redirect_fd(const char *path, int flags, int target_fd)`, handles both cases so we don't write the same code twice: `<` opens the file with `INPUT_FLAGS = O_RDONLY` and puts it on `STDIN_FILENO`, and `>` opens it with `OUTPUT_FLAGS = O_WRONLY | O_CREAT | O_TRUNC` and `OUTPUT_PERMISSIONS = 0644` and puts it on `STDOUT_FILENO`.
  - It opens the file with `open()`, copies the new descriptor onto `target_fd` with `dup2()` (unless `fd` is already equal to `target_fd`), then closes the extra descriptor with `close()`, since we don't need it anymore.
  - We check every call (`open`, `dup2`, `close`) for `-1`. If `dup2()` fails, we still close `fd` so we don't leak a descriptor.
- **Redirecting only in the child (`execute_command`):** `apply_redirections()` is called in the child (`pid == 0`), just before `execvp()`. The file descriptor table is copied by `fork()`, so changing it in the child doesn't affect the father: the shell keeps reading from and writing to the terminal. And since `exec` keeps the open descriptors, the new program writes to the file without knowing it.

**Test and console output:**

Redirecting the standard output (`ls > filelist.txt`), then checking the file with `cat filelist.txt`:

![Q7 — Standard output redirection with >](images/q7_stdout.jpeg)

<!-- Uncomment once the input redirection (<) screenshot is added:
Standard input redirection (`wc -l < filelist.txt`):

![Q7 — Standard input redirection with <](images/q7_stdin.jpeg)
-->

*(No warnings with `gcc -Wall -Wextra`. `ls > filelist.txt` creates `filelist.txt` and the prompt shows `[exit:0|2ms]`.)*
