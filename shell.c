#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <signal.h>

pid_t fg_pid = 0;
#define MAX_COMMAND_LINE_LEN 1024
#define MAX_COMMAND_LINE_ARGS 128

char prompt[] = "> ";
char delimiters[] = " \t\r\n";
extern char **environ;

// Signal handler for SIGINT (Ctrl+C)
void sigint_handler(int sig_num) {
  // Signal handler for the 10-second timeout (SIGALRM)
void sigalrm_handler(int sig_num) {
    if (fg_pid > 0) {
        // write() is async-signal-safe. We use it instead of printf.
        write(STDOUT_FILENO, "\nProcess killed due to timeout\n", 31);
        
        // Terminate the child process
        kill(fg_pid, SIGKILL); 
    }
}
    // We use write() instead of printf() inside signal handlers because 
    // write() is "async-signal-safe" (guaranteed not to crash if interrupted).
    // This just prints a newline so the terminal looks clean after pressing Ctrl+C.
    write(STDOUT_FILENO, "\n", 1); 
}
int main() {
  // Register the signal handler so the shell doesn't die on Ctrl+C
    signal(SIGINT, sigint_handler);
    signal(SIGALRM, sigalrm_handler); 
  // Stores the string typed into the command line.
    char command_line[MAX_COMMAND_LINE_LEN];
    char cmd_bak[MAX_COMMAND_LINE_LEN];
  
    // Stores the tokenized command line input.
    char *arguments[MAX_COMMAND_LINE_ARGS];
    	
    while (true) {
      
          do { 
            // 0. Modify the prompt to print the current working directory
            char cwd[1024];
            if (getcwd(cwd, sizeof(cwd)) != NULL) {
                printf("%s> ", cwd);
            } else {
                perror("getcwd() error");
                printf("%s", prompt); // Fallback to standard prompt
            }
            fflush(stdout);

            if ((fgets(command_line, MAX_COMMAND_LINE_LEN, stdin) == NULL) && ferror(stdin)) {
                fprintf(stderr, "fgets error");
                exit(0);
            }
 
          } while(command_line[0] == 0x0A);  // while just ENTER pressed
        // If the user input was EOF (ctrl+d), exit the shell.
        if (feof(stdin)) {
            printf("\n");
            fflush(stdout);
            fflush(stderr);
            return 0;
        }
        int arg_count = 0;
        // Get the first token
        char *token = strtok(command_line, delimiters);

        // Walk through the rest of the tokens
        while (token != NULL && arg_count < (MAX_COMMAND_LINE_ARGS - 1)) {
            // Check if the token is an environment variable (starts with '$')
            if (token[0] == '$') {
                // skip the '$' character and get the variable
                char *env_val = getenv(token + 1); 
                if (env_val != NULL) {
                    arguments[arg_count] = env_val;
                } else {
                    arguments[arg_count] = ""; // Empty string if var doesn't exist
                }
            } else {
                arguments[arg_count] = token;
            }
            
            arg_count++;
            token = strtok(NULL, delimiters);
        }
        // Null-terminate the arguments array (required by execvp later)
        arguments[arg_count] = NULL;

      
        // 2. Implement Built-In Commands
        // If nothing was typed, just loop back
        if (arguments[0] == NULL) {
            continue;
        }

        // --- EXIT ---
        if (strcmp(arguments[0], "exit") == 0) {
            exit(0);
        }

        // --- CD ---
        else if (strcmp(arguments[0], "cd") == 0) {
            if (arguments[1] != NULL) {
                if (chdir(arguments[1]) != 0) {
                    perror("cd failed");
                }
            } else {
                fprintf(stderr, "cd: missing argument\n");
            }
            continue;
        }

        // --- PWD ---
        else if (strcmp(arguments[0], "pwd") == 0) {
            char cwd[1024];
            if (getcwd(cwd, sizeof(cwd)) != NULL) {
                printf("%s\n", cwd);
            }
            continue;
        }

        // --- ECHO ---
        else if (strcmp(arguments[0], "echo") == 0) {
            for (int i = 1; arguments[i] != NULL; i++) {
                printf("%s ", arguments[i]);
            }
            printf("\n");
            continue;
        }

        // --- ENV ---
        else if (strcmp(arguments[0], "env") == 0) {
            if (arguments[1] != NULL) {
                // If they typed `env greeting`, print just that variable
                char *env_val = getenv(arguments[1]);
                if (env_val != NULL) {
                    printf("%s\n", env_val);
                }
            } else {
                // Print all environment variables
                for (int i = 0; environ[i] != NULL; i++) {
                    printf("%s\n", environ[i]);
                }
            }
            continue;
        }

        // --- SETENV ---
        else if (strcmp(arguments[0], "setenv") == 0) {
            if (arguments[1] != NULL && arguments[2] != NULL) {
                if (setenv(arguments[1], arguments[2], 1) != 0) {
                    perror("setenv failed");
                }
            } else {
                fprintf(stderr, "setenv: missing arguments. Usage: setenv <var> <value>\n");
            }
            continue;
        }
    
        // TASK 3: Check for background process '&'
        bool run_in_background = false;
        
        // Find the last argument index
        int last_arg_index = 0;
        while (arguments[last_arg_index] != NULL) {
            last_arg_index++;
        }
        
        // If there are arguments, check if the last one is '&'
        if (last_arg_index > 0 && strcmp(arguments[last_arg_index - 1], "&") == 0) {
            run_in_background = true;
            arguments[last_arg_index - 1] = NULL; // Remove '&' so execvp doesn't see it
        }
        
        int pipe_index = -1;
        // 1. Scan for the pipe symbol
        for (int i = 0; arguments[i] != NULL; i++) {
            if (strcmp(arguments[i], "|") == 0) {
                pipe_index = i;
                break;
            }
        }

        if (pipe_index != -1) {
            // We found a pipe! Split the command into left and right sides.
            arguments[pipe_index] = NULL; // Replace "|" with NULL to terminate the left array
            char **left_cmd = arguments;
            char **right_cmd = &arguments[pipe_index + 1];

            // 2. Create the pipe
            int fd[2];
            if (pipe(fd) == -1) {
                perror("Pipe failed");
                continue;
            }

            // 3. Fork the FIRST child (Left side of the pipe)
            pid_t pid1 = fork();
            if (pid1 == 0) {
                signal(SIGINT, SIG_DFL); // Reset signal handler
                
                // Connect standard output to the WRITE end of the pipe
                dup2(fd[1], STDOUT_FILENO);
                
                // Close both ends of the pipe in the child (dup2 made a copy)
                close(fd[0]);
                close(fd[1]);
                
                if (execvp(left_cmd[0], left_cmd) == -1) {
                    printf("execvp() failed for left command\n");
                    exit(1);
                }
            }

            // 4. Fork the SECOND child (Right side of the pipe)
            pid_t pid2 = fork();
            if (pid2 == 0) {
                signal(SIGINT, SIG_DFL); // Reset signal handler
                
                // Connect standard input to the READ end of the pipe
                dup2(fd[0], STDIN_FILENO);
                
                // Close both ends of the pipe in the child
                close(fd[0]);
                close(fd[1]);
                
                if (execvp(right_cmd[0], right_cmd) == -1) {
                    printf("execvp() failed for right command\n");
                    exit(1);
                }
            }

            // 5. Parent process cleanup
            // The parent MUST close both ends of the pipe, or the children will hang forever waiting for data
            close(fd[0]);
            close(fd[1]);
            
            // Wait for both children to finish
            waitpid(pid1, NULL, 0);
            waitpid(pid2, NULL, 0);
            
            // Skip the rest of the loop so we don't trigger the normal single-command fork
            continue; 
        }
        
        pid_t pid = fork();
        if (pid < 0) {
            // Fork failed
            perror("fork failed");
            continue;
        } 
          else if (pid == 0) {
            // Child process: Reset SIGINT to default
            signal(SIGINT, SIG_DFL);
            
            // --- TASK 6: I/O REDIRECTION ---
            for (int i = 0; arguments[i] != NULL; i++) {
                
                // 1. Output Redirection (>)
                if (strcmp(arguments[i], ">") == 0) {
                    // Open file for writing (create if needed, truncate if it exists)
                    // 0644 gives standard read/write permissions to the file
                    int out_fd = open(arguments[i+1], O_WRONLY | O_CREAT | O_TRUNC, 0644);
                    if (out_fd < 0) {
                        perror("Failed to open output file");
                        exit(1);
                    }
                    // Redirect Standard Output (1) to the file
                    dup2(out_fd, STDOUT_FILENO);
                    close(out_fd); // Clean up the loose file descriptor
                    
                    // Hide the ">" and filename from execvp!
                    arguments[i] = NULL; 
                    break; 
                }
                
                // 2. Input Redirection (<)
                else if (strcmp(arguments[i], "<") == 0) {
                    // Open file for reading
                    int in_fd = open(arguments[i+1], O_RDONLY);
                    if (in_fd < 0) {
                        perror("Failed to open input file");
                        exit(1);
                    }
                    // Redirect Standard Input (0) to the file
                    dup2(in_fd, STDIN_FILENO);
                    close(in_fd);
                    
                    // Hide the "<" and filename from execvp!
                    arguments[i] = NULL; 
                    break;
                }
            }
            if (execvp(arguments[0], arguments) == -1) {
                printf("execvp() failed: No such file or directory\nAn error occurred.\n");
                exit(1); 
            }
        }
          else {
            // 4. The parent process waits ONLY if it's not a background process
            if (!run_in_background) {
                fg_pid = pid; // 1. Record the foreground process ID
                alarm(10);    // 2. Start the 10-second countdown clock
                
                int status;
                waitpid(pid, &status, 0); // 3. Wait for the child
                
                alarm(0);     // 4. If waitpid finishes early, cancel the alarm!
                fg_pid = 0;   // 5. Clear the global variable
            } else {
                printf("[Background Process Started] PID: %d\n", pid);
            }
        }
    return -1;
}