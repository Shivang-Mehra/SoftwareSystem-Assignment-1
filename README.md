# SoftwareSys shell

## 1. Basic commands

Runs normal programs like `ls`, `cat file.txt`, `grep -n word file.txt`. The line gets split into words, then we `fork()` a child and the child runs the program with `execvp`. The parent waits for it to finish. `exit` is handled by the shell itself so it closes the shell, and an empty line just gets ignored.

Code: `read_command_line`, `parse_command`, `launch_command`, `child`.

## 2. Commands with redirection

`>` writes the output of a command to a file (overwriting it), `>>` adds to the end of a file and `<` reads the input of a command from a file, e.g. `sort txt/phrases.txt > txt/sorted.txt`.
- The redirection words are found in the list of arguments and cut off, so the program only sees its own arguments.
- In the child we `open()` the file, use `dup2()` to put it in place of stdout or stdin, then run the program.
- A missing file name or a file that doesn't exist gives an error message instead of crashing.

Code: `redirection_type`, `apply_redirections`, `apply_redirection`, `exec_stage`.

## 3. Support for cd

`cd` is built into the shell and uses `chdir()`, because if a child process did it, the shell's own folder wouldn't change. It supports `cd folder`, `cd ..`, `cd` on its own (goes to home) and `cd -` (goes back to the previous folder).

The prompt shows the current folder using `getcwd()` and updates after every `cd`. See the extensions for what it looks like now.

Code: `init_lwd`, `is_cd`, `run_cd`, `construct_shell_prompt`.

## 4. Commands with pipes

Pipes work for any number of commands, e.g. `cat txt/phrases.txt | grep burn | sort | wc -l`.
- The line is split at each `|` and every part is parsed into its own list of words.
- For N commands we make N-1 pipes with `pipe()`.
- Each command gets its own child. It reads from the pipe before it and writes to the pipe after it using `dup2` (the first one only writes, the last one only reads).
- Each child closes all the pipe ends before running its program, otherwise the pipeline hangs waiting for input that never ends.
- The parent closes its pipe ends too and waits for every child.
- Any command in the pipeline can also have a redirect, e.g. `tr a-z A-Z < txt/phrases.txt | sort > out.txt`.

Code: `command_with_pipe`, `split_at_depth0`, `create_pipes`, `connect_pipe_ends`, `close_all_pipes`, `wait_for_children`, `launch_program_with_pipes`.

## 5. Batched commands

`;` runs commands one after another, whether or not the one before worked, e.g. `mkdir results ; cat txt/phrases.txt | sort > results/out.txt ; echo done`.
- The line is split at each `;`, and every part is run on its own (as a `cd`, a pipeline or a normal command).
- The split ignores any `;` that is inside brackets or quotes.

Code: `command_with_batch`, `split_at_depth0`, `launch_batch_commands`, `run_unit`, `run_line`.

## 6. Subshells

`( ... )` runs a group of commands in a child process, e.g. `(cd txt ; ls) ; pwd`. The `cd` only affects the subshell, so `pwd` still shows the original folder.
- A subshell is a copy of our own shell. We `fork()`, and the child runs the s3 program again with the text between the brackets as `argv[1]`.
- When `main` gets an argument it just runs that text and exits, without showing a prompt.
- Subshells work on their own, inside batches, in pipelines (`(cd txt ; cat phrases.txt) | sort | head`), and can have a redirect after them (`(echo a ; echo b) > file`).

Code: `parse_stage`, `matching_bracket`, `child_subshell`, `exec_stage`, and the `argc > 1` part of `main`.

## 7. Nested subshells

Subshells can go inside other subshells to any depth, e.g. `((echo a ; echo b) ; echo c)`.
- When we split on `;` or `|` we keep a count of how many brackets are open, and only split when it is 0.
- Anything inside brackets is passed to the new shell as it is, and that shell splits it again, so nesting works by itself.

Code: `has_delim_at_depth0`, `split_at_depth0`, `matching_bracket`.

## 8. Stretch goals / extensions

**Input and output redirection together**
`sort < unsorted.txt > sorted.txt` works. All the redirection words in a command are applied one by one. This works in normal commands, in pipelines and in subshells.
Code: `apply_redirections`.

**Custom prompt**
The prompt shows the user, the machine and the folder, e.g. `[harshit@HSLaptop ~/software/project s3]$`. The home folder is shortened to `~`.
Code: `construct_shell_prompt`.

**Command history**
- The up and down arrows go through earlier commands. If you had typed something half way, pressing down at the end brings it back.
- To get the arrow keys we turn off the terminal's own line editing while the line is being typed (using `termios`) and read the keys one at a time. It is turned back on before the command runs, so other programs are not affected.
- Backspace works, Ctrl+C drops the current line and Ctrl+D on an empty line exits.
- History is saved in `~/.s3_history`, so it is still there next time. The same command twice in a row is only saved once.
- The `history` command prints the list. It works in pipes and redirects too, e.g. `history | grep cd`.
- If the input is not a terminal (e.g. a file is piped in), the normal line reading is used instead.

Code: `edit_line`, `replace_line`, `history_path`, `history_add`, `history_get`, `history_count`, `print_history`.

**Quotes**
Single and double quotes keep text together as one argument and are removed from it, so `echo "hello world"` prints `hello world` and `echo "a ; b"` prints `a ; b`. Any `;`, `|` or brackets inside quotes are ignored by the splitting.
Code: `quote_mark`, `parse_command`, and the splitting functions.

**Error messages**
Unbalanced brackets, a redirect with no file name, an empty command in a pipeline (`ls | | cat`) and text after a subshell's closing bracket all print a clear message and don't crash.

## How the code is organised

Every command, whether it is a program, a redirect or a subshell, goes through the same two functions.
- `parse_stage` turns one piece of text into a list of arguments (or, for a subshell, the text inside the brackets plus any redirect after it).
- `exec_stage` runs in the child. It applies the redirects, then becomes the program or the subshell.

Normal commands (`launch_command`), every command in a pipeline (`launch_program_with_pipes`) and subshells all use these two, so the redirect and subshell code is only written once. Because of this some of the function names suggested in the assignment were replaced:

- `launch_program` is now `launch_command`
- `command_with_redirection` and `launch_program_with_redirection` are replaced by `apply_redirections` and `exec_stage`
- `child_with_output_redirected` and `child_with_input_redirected` are replaced by `apply_redirection`