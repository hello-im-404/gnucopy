#ifndef BUILTINS_H
#define BUILTINS_H

#include "include.h"

int shell_cd(char **args);
int shell_help(char **args);
int shell_exit(char **args);
int shell_env(char **args);
int shell_num_builtins();

extern char *builtin_str[];
extern int (*builtin_func[]) (char **);

#endif
