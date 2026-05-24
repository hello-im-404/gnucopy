#include "../include/utils.h"
#include "../include/get_cmd.h"
#include "../include/prompt.h"
#include "../include/include.h"
#include "../include/builtins.h"

int parse_redirections(char **args) {
    for (int i = 0; args[i] != NULL; ) {
        if (strcmp(args[i], ">") == 0 || strcmp(args[i], ">>") == 0 || strcmp(args[i], "<") == 0) {
            char *op = args[i];
            char *file = args[i + 1];
            if (file == NULL) {
                fprintf(stderr, "shell: syntax error near unexpected token `newline'\n");
                return -1;
            }
            int fd;
            if (strcmp(op, ">") == 0) {
                fd = open(file, O_WRONLY | O_CREAT | O_TRUNC, 0644);
            } else if (strcmp(op, ">>") == 0) {
                fd = open(file, O_WRONLY | O_CREAT | O_APPEND, 0644);
            } else { 
                fd = open(file, O_RDONLY);
            }
            
            if (fd < 0) {
                perror("shell");
                return -1;
            }
            
            if (strcmp(op, "<") == 0) {
                dup2(fd, STDIN_FILENO);
            } else {
                dup2(fd, STDOUT_FILENO);
            }
            close(fd);

            for (int k = i; args[k] != NULL; k++) {
                args[k] = args[k + 2];
                if (args[k] == NULL) break;
            }
        } else {
            i++;
        }
    }
    return 0;
}

void execute_single_command(char **args, int in_fd, int out_fd) {
    if (in_fd != STDIN_FILENO) {
        dup2(in_fd, STDIN_FILENO);
        close(in_fd);
    }
    if (out_fd != STDOUT_FILENO) {
        dup2(out_fd, STDOUT_FILENO);
        close(out_fd);
    }

    if (parse_redirections(args) == -1) {
        exit(EXIT_FAILURE);
    }

    if (args[0] == NULL) exit(EXIT_SUCCESS);

    for (int i = 0; i < shell_num_builtins(); i++) {
        if (strcmp(args[0], builtin_str[i]) == 0) {
            exit((*builtin_func[i])(args));
        }
    }

    if (execvp(args[0], args) == -1) {
        perror("shell");
    }
    exit(EXIT_FAILURE);
}

int execute_pipeline(char **args) {
    int num_cmds = 0;
    int cmds_cap = 64;
    char ***cmds = malloc(cmds_cap * sizeof(char **));
    if (!cmds) {
        perror("malloc");
        return 1;
    }
    int start = 0;
    
    for (int i = 0; ; i++) {
        if (args[i] == NULL || strcmp(args[i], "|") == 0) {
            int end = i;
            int cmd_argc = end - start;
            cmds[num_cmds] = malloc((cmd_argc + 1) * sizeof(char *));
            if (!cmds[num_cmds]) {
                perror("malloc");
                return 1;
            }
            for (int j = 0; j < cmd_argc; j++) {
                cmds[num_cmds][j] = args[start + j];
            }
            cmds[num_cmds][cmd_argc] = NULL;
            num_cmds++;
            if (num_cmds >= cmds_cap) {
                cmds_cap *= 2;
                char ***new_cmds = realloc(cmds, cmds_cap * sizeof(char **));
                if (!new_cmds) {
                    perror("realloc");
                    return 1;
                }
                cmds = new_cmds;
            }
            if (args[i] == NULL) break;
            start = i + 1;
        }
    }

    if (num_cmds == 1) {
        for (int i = 0; i < shell_num_builtins(); i++) {
            if (strcmp(cmds[0][0], builtin_str[i]) == 0) {
                fflush(stdout);
                int saved_stdin = dup(STDIN_FILENO);
                int saved_stdout = dup(STDOUT_FILENO);
                
                int res = 1;
                if (parse_redirections(cmds[0]) == 0) {
                    if (cmds[0][0] != NULL) {
                        res = (*builtin_func[i])(cmds[0]);
                        fflush(stdout);
                    }
                } else {
                    res = 1;
                }

                dup2(saved_stdin, STDIN_FILENO);
                dup2(saved_stdout, STDOUT_FILENO);
                close(saved_stdin);
                close(saved_stdout);

                for(int k=0; k<num_cmds; k++) free(cmds[k]);
                free(cmds);
                return res;
            }
        }
    }

    int pipefds[2 * (num_cmds - 1)];
    for (int i = 0; i < num_cmds - 1; i++) {
        if (pipe(pipefds + i * 2) < 0) {
            perror("shell");
            for(int k=0; k<num_cmds; k++) free(cmds[k]);
            free(cmds);
            return 1;
        }
    }

    for (int i = 0; i < num_cmds; i++) {
        pid_t pid = fork();
        if (pid == 0) {
            if (i > 0) {
                dup2(pipefds[(i - 1) * 2], STDIN_FILENO);
            }
            if (i < num_cmds - 1) {
                dup2(pipefds[i * 2 + 1], STDOUT_FILENO);
            }

            for (int j = 0; j < 2 * (num_cmds - 1); j++) {
                close(pipefds[j]);
            }
            execute_single_command(cmds[i], STDIN_FILENO, STDOUT_FILENO);
        } else if (pid < 0) {
            perror("shell");
        }
    }

    for (int i = 0; i < 2 * (num_cmds - 1); i++) close(pipefds[i]);
    for (int i = 0; i < num_cmds; i++) wait(NULL);

    for(int i=0; i<num_cmds; i++) free(cmds[i]);
    free(cmds);
    return 1;
}

void handle_sigint(int sig) {
    (void)sig;
    printf("\n");
}

int main(int argc, char *argv[]) {
    (void)argc; (void)argv;
    signal(SIGINT, handle_sigint);
    char *line;
    char **args;
    int status = 1;
    char user[100], hostname[100], cwd[1024];

    if (getlogin_r(user, sizeof(user)) != 0) {
        char *user_env = getenv("USER");
        if (user_env) strncpy(user, user_env, sizeof(user)-1);
        else strcpy(user, "user");
    }
    gethostname(hostname, sizeof(hostname));

    while (status) {
        if (isatty(STDIN_FILENO)) {
            getcwd(cwd, sizeof(cwd));
            prompt(user, hostname, cwd);
            fflush(stdout);
        }
        line = get_cmd();
        if (line == NULL) break;
        args = split_line(line);
        if (args[0] != NULL) {
            status = execute_pipeline(args);
        }
        
        for (int i = 0; args[i] != NULL; i++) {
            free(args[i]);
        }
        free(args);
        free(line);
    }
    return 0;
}
