#include "../include/builtins.h"

char *builtin_str[] = {
  "cd",
  "help",
  "exit",
  "env"
};

int (*builtin_func[]) (char **) = {
  &shell_cd,
  &shell_help,
  &shell_exit,
  &shell_env
};

int shell_num_builtins() {
  return sizeof(builtin_str) / sizeof(char *);
}

int shell_env(char **args)
{
  (void)args;
  extern char **environ;
  for (char **env = environ; *env != NULL; env++) {
    printf("%s\n", *env);
  }
  return 1;
}

int shell_cd(char **args)
{
  if (args[1] == NULL) {
    fprintf(stderr, "shell: expected argument to \"cd\"\n");
  } else {
    if (chdir(args[1]) != 0) {
      perror("shell");
    }
  }
  return 1;
}

int shell_help(char **args)
{
  int i;
  (void)args;
  printf("Shell built-in functions:\n");
  for (i = 0; i < shell_num_builtins(); i++) {
    printf("  %s\n", builtin_str[i]);
  }
  printf("Use the man command for information on other programs.\n");
  return 1;
}

int shell_exit(char **args)
{
  if (args[1] != NULL) {
    exit(atoi(args[1]));
  }
  return 0;
}
