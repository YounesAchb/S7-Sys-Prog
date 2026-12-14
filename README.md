# EnseaSH — Tiny Shell in C

**Course:** System Programming — 2nd Year, Computer Science Major (ENSEA)  
**Instructors:** C. Barès, N. Papazoglou  
**Authors:** Thomas Couderc & Younes Achbad

---

## Overview

`enseash` is a micro-shell written in C for the System Programming synthesis lab. It runs the commands typed by the user and shows in the prompt how each one ended (exit code or signal) and how long it took.

Lab rules we followed: only system calls (`read`, `write`, `fork`, `exec*`, `wait`, `open`, `dup2`...), no `printf()` (its buffering doesn't mix well with `read`/`write`) and no `system()`, only `strn...` string functions, named constants instead of magic numbers, code and comments in English, and one file per question.

**Environment:** Ubuntu VM (QEMU), edited from macOS with VS Code Remote-SSH (key-based login). Everything is compiled and run inside the VM.

```bash
gcc -Wall -Wextra -o enseash q<N>_enseash.c
./enseash
```
Every version compiles without warnings.

**Progress:** Q1 to Q8 done, Q9 (background) not done.

---

## Q1 — Welcome message and prompt

All output goes through `write()` on `STDOUT_FILENO` (descriptors 0, 1, 2 are already open when a process starts). Two helpers avoid repeating code: `write_to_fd()` (length computed with `strnlen`) and `write_string()`. If `write()` fails, we print an error on `STDERR_FILENO` and exit with `EXIT_FAILURE`.

![Q1 console output](images/q1_console.jpeg)

---

## Q2 — REPL and simple commands

- `read_command()` reads the line with `read()` (max `COMMAND_SIZE - 1` bytes), adds the `'\0'` and removes the `'\n'`.
- `execute_command()` uses fork/exec: the child runs `execlp(command, command, NULL)` (looked up in `PATH`), and the father waits with `wait()`, which also prevents the child from staying a zombie.
- If `execlp()` fails, the child prints an error and calls `exit(EXIT_FAILURE)`. Otherwise it would keep running the shell loop and we would have two shells.
- Every system call is checked for `-1`.

![Q2 console output](images/q2_console.jpeg)

*An unknown command (`zdzqvds`) just prints an error and returns to the prompt.*

---

## Q3 — `exit` and `Ctrl+D`

- `exit` is handled by the shell itself (run in a child, it would only stop the child). We compare with `strncmp(command, "exit", sizeof("exit"))`: including the `'\0'` means only the exact word matches.
- `Ctrl+D` makes `read()` return `0` (end of file): we print a newline, then `Bye bye...`.

| `exit` | `Ctrl+D` |
|---|---|
| ![Q3 exit command](images/q3_exit.jpeg) | ![Q3 Ctrl+D](images/q3_ctrl_d.jpeg) |

---

## Q4 — Exit code or signal in the prompt

`execute_command()` now returns the status filled by `wait()`. `build_prompt()` decodes it with the `<sys/wait.h>` macros:
- `WIFEXITED` → `enseash [exit:WEXITSTATUS] % `
- `WIFSIGNALED` → `enseash [sign:WTERMSIG] % `

The prompt is built with `snprintf()` and printed with `write()`. A `has_status` flag keeps the first prompt as `enseash % `.

Exit codes (`date` → 0, `false` → 1, unknown command → 1):

![Q4 exit codes](images/q4_exit_codes.jpeg)

Signal: `yes` running in `enseash` (terminal 1), killed with `pkill -9 yes` from terminal 2:

![Q4 pkill from terminal 2](images/q4_pkill_terminal2.jpeg)

![Q4 signal in terminal 1](images/q4_signal_terminal1.jpeg)

---

## Q5 — Execution time

We call `clock_gettime(CLOCK_MONOTONIC, ...)` just before `fork()` and just after `wait()`. We use the monotonic clock because, unlike `CLOCK_REALTIME`, it doesn't jump when the system time changes. `elapsed_ms()` converts the two `timespec` into milliseconds. Prompt: `[exit:%d|%ldms]` or `[sign:%d|%ldms]`.

`cat` stopped with `Ctrl+D` after ~3.2 s, then a second `cat` killed with `SIGKILL` after ~8.2 s:

![Q5 exit with time](images/q5_exit_time.jpeg)

![Q5 signal with time](images/q5_signal_time.jpeg)

---

## Q6 — Commands with arguments

- `parse_arguments()` splits the line on spaces and tabs in place: each separator is replaced by `'\0'` and `argv[i]` points into the buffer (no `strtok`, no `malloc`). `argv` ends with `NULL`, as `exec*` expects.
- At most `MAX_ARGS` (32) arguments. A line with only spaces is ignored.
- `execlp()` is replaced by `execvp(argv[0], argv)`: arguments passed as an array, still looked up in `PATH`.
- `exit` is now detected on `argv[0]`, so surrounding spaces are fine.

![Q6 ls -l](images/q6_ls_l.jpeg)

![Q6 fortune and hostname](images/q6_fortune_hostname.jpeg)

---

## Q7 — Redirections `<` and `>`

- `extract_redirections()` looks for `<` and `>` in `argv`, saves the file names in a `redirections_t` structure, and removes them from `argv` before `execvp()`. A missing file name or command prints an error.
- `redirect_fd(path, flags, target_fd)` handles both cases: `open()` the file (`O_RDONLY` for `<`, `O_WRONLY | O_CREAT | O_TRUNC` with mode `0644` for `>`), `dup2()` it onto `STDIN_FILENO` or `STDOUT_FILENO`, then `close()` the extra descriptor.
- This is done in the child, just before `execvp()`. The child has its own copy of the descriptor table (made by `fork()`), so the shell keeps using the terminal, and `exec` keeps the redirected descriptors for the new program.

`ls > filelist.txt`, then checked with `cat filelist.txt`:

![Q7 — Standard output redirection with >](images/q7_stdout.jpeg)

<!-- Uncomment once the input redirection (<) screenshot is added:
Standard input redirection (`wc -l < filelist.txt`):

![Q7 — Standard input redirection with <](images/q7_stdin.jpeg)
-->

---

## Q8 — Pipes `|`

- `split_pipe()` finds `|` in `argv`, replaces it with `NULL` and returns a pointer to the right command: both commands share the same buffer, no copy. `| wc` or `ls |` prints `Error: missing command`.
- Each side is a `command_t` (`argv` + its own `<` / `>` redirections), so `ls | wc -l > count.txt` also works.
- `execute_pipeline()` creates the pipe with `pipe()` **before** forking, so both children inherit it. The left child `dup2()`s the write end onto `STDOUT_FILENO`, the right child `dup2()`s the read end onto `STDIN_FILENO`. Both run at the same time.
- Every process closes the pipe ends it doesn't use, including the father. Otherwise the reader never gets end-of-file and the shell blocks (checked with `yes | head -3`).
- The father waits for both children with `waitpid()`. The prompt shows the status of the right command, like bash (`ls | grep zzz` → `[exit:1|...]`).

![Q8 — ls | wc -l](images/q8_pipe.jpeg)
