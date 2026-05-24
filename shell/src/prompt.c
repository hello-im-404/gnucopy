#include "../include/prompt.h"

void prompt(char *user, char *hostname, char* dir)
{
    printf("%s@%s:%s (*) ", user, hostname, dir);
}
