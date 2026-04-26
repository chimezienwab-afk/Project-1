#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <signal.h>

#define MAX_COMMAND_LINE_LEN 1024
#define MAX_COMMAND_LINE_ARGS 128

char prompt[] = "> ";
char delimiters[] = " \t\r\n";
extern char **environ;



int main() {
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

        // TODO:
        // 
        
			  // 0. Modify the prompt to print the current working directory
			  
			
        // 1. Tokenize the command line input (split it on whitespace)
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
    
        // 3. Create a child process which will execute the command line input
        pid_t pid = fork();

        if (pid < 0) {
            // Fork failed
            perror("fork failed");
            continue;
        } 
        else if (pid == 0) {
            // Child process: Execute the command
            // execvp takes the command name, and the array of arguments
            if (execvp(arguments[0], arguments) == -1) {
                // If execvp returns, it means it failed to find/run the command
                printf("execvp() failed: No such file or directory\nAn error occurred.\n");
                exit(1); // Terminate the child process so it doesn't become a zombie
            }
        } 
        else {
      
        // 4. The parent process should wait for the child to complete 
            // (We will modify this in Task 3 for background processes)
            int status;
            waitpid(pid, &status, 0); 
        }
      
      
        // Hints (put these into Google):
        // man fork
        // man execvp
        // man wait
        // man strtok
        // man environ
        // man signals
        
        // Extra Credit
        // man dup2
        // man open
        // man pipes
    }
    // This should never be reached.
    return -1;
}