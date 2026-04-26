Chimezie Nwabuebo

Introduction

The goal of this project was to create a C-based command-line interface called Quash from the ground up. I wanted to get a better grasp of key operating system concepts such as process management, fork-exec-wait, pipes, and signal handling.

Instead of building the shell all at once, I took an incremental and modular approach. I first focused on getting the core read-evaluate-print (REPL) loop and string parsing to work well. Once that was solid, I moved on to handling multiple processes and memory pipes. This foundation made it easier to add more features later.

Core Architecture and Tokenization (Task 1)

Quash runs an endless while(true) loop that keeps prompting the user for input.

Prompt & Environment Variables:
To create a dynamic prompt, I used the getcwd() system call. I set up a 1024-byte buffer and showed the current working directory at the start of each loop.

Design Decision: Tokenization
I used strtok() to break the input command line into a null-terminated array of arguments. Spaces, tabs, and newlines act as separators, which help ensure user input is parsed correctly.
I chose to handle tokenization so the shell can scan for environment variables. If a token starts with $, the parser removes it and sends the rest to getenv(). Before running the command, the token is replaced with the variable's value. This makes environment variables work the same for both built-in commands like echo and external programs.

Internal Commands:
Commands that change the shell's state need to run in the main process, not in the background. I used strcmp() in the main loop to handle commands like exit, cd, pwd, echo, env, and setenv. For example, cd uses chdir() to change the directory, and setenv updates the environment block directly.

Running and Backgrounding a Process (Tasks 2 and 3)

Besides running standard external commands like ls or grep, I used the common fork-exec-wait pattern. This means creating a new process with fork, running a program in it with exec, and waiting for it to finish with wait.

Forking processes :
If the command is not built-in, Quash calls fork() to make a child process. The child uses execvp() to run the requested program, using the PATH to find it. The parent calls waitpid() to wait for the child to finish, so the prompt does not appear too soon.

Background Processing:
Before forking, I check if & is at the end of the arguments array. If it is, I remove it to avoid issues with execvp and set a run_in_background flag. If this flag is true, the parent skips waitpid() and returns to the loop while the child continues running.

Signal Handling and Timeouts (Tasks 4 and 5)

Handling asynchronous signals, especially SIGINT (Ctrl+C) and SIGALRM (timer), was one of the more complex parts of the design.

Ctrl+C (SIGINT):
Normally, pressing Ctrl+C sends SIGINT to the foreground process group and would close the Quash shell. To prevent this, I set up a custom signal handler with signal(SIGINT, sigint_handler) in main(). I ensured the handler was async-signal-safe by using write() instead of printf() to print a newline, since printf() is not always safe when the program is interrupted.

When fork() is used, the child process gets the parent's signal handlers. If not handled, long-running child processes like sleep 100 would ignore Ctrl+C. To fix this, I reset the signal handler in the child to its default with signal(SIGINT, SIG_DFL) right before execvp(). This way, foreground jobs can be stopped without closing the parent shell.

Process Timeout (SIGALRM)
To meet the requirement of killing foreground processes that run for more than 10 seconds, I created a global variable (pid_t fg_pid) to store the current foreground child's ID. The parent calls alarm(10) and then waitpid().

* If the child finishes early, the alarm(0) is called right away to stop the timer. If 10 seconds pass, the OS sends SIGALRM. My custom signal handler catches this, reads fg_pid, and uses kill(fg_pid, SIGKILL) to end the stuck process.

Input/Output Redirection and Piping (Task 6 - Extra Credit)

I added standard IO redirection and piping to make the shell more useful. These features rely a lot on dup2().

Redirection (> and <):
In the child process, before execvp, the program checks for < or >. If found, I open the target file with open() using O_CREAT | O_TRUNC to make sure the file is new. Then I use dup2() to redirect STDOUT_FILENO or STDIN_FILENO to the new file. Finally, I set the < and> in the argument array to NULL so the program does not interpret the redirection symbols.

| Piping:
Adding piping required changing the architecture, since it requires two child processes to run simultaneously.
When the shell finds a | (pipe symbol), it splits the arguments into two arrays: left_cmd and right_cmd. I used the pipe() system call to create a one-way, in-memory data channel for inter-process communication.

1. The shell forks the first child (the left command) and uses dup2() to redirect its standard output to the write end of the pipe.
2. The shell then forks a second child (the right command) and uses dup2() to connect its standard input to the pipe's read end.
3. To prevent memory leaks, I made sure the parent process closes both ends of the pipe after forking. If the parent leaves the write end open, the right-side command will wait forever for an EOF that never comes.

Conclusion

Building Quash taught me a lot about managing parent-child processes. Debugging race conditions gave me a deeper understanding of kernel-level system calls. I ran into issues like background processes fighting for standard output or pipes hanging because of unclosed file descriptors. In the end, Quash meets all the requirements and extra-credit features. It is lightweight, reliable, and can handle complex command chaining and process management.# Project-1
# Project-1
# Project-1
