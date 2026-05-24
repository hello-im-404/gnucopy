#include "../include/utils.h"
#include <string.h>
#include <stdlib.h>

void highlight_dir(char *dir)
{
    char *highlight = "\033[1;32m";
    printf("%s%s\033[0m", highlight, dir);
}

void highlight_file(char *file)
{
    char *highlight = "\033[1;31m";
    printf("%s%s\033[0m", highlight, file);
}

char **split_line(char *line)
{
    int bufsize = 64, position = 0;
    char **tokens = malloc(bufsize * sizeof(char*));
    char *token;

    if (!tokens)
    {
        fprintf(stderr, "shell: allocation error\n");
        exit(EXIT_FAILURE);
    }

    char *processed_line = malloc(strlen(line) * 3 + 1);
    int j = 0;
    for (int i = 0; line[i] != '\0'; i++) {
        if (line[i] == '|' || line[i] == '>' || line[i] == '<') {
            processed_line[j++] = ' ';
            processed_line[j++] = line[i];
            if (line[i] == '>' && line[i+1] == '>') {
                processed_line[j++] = line[++i];
            }
            processed_line[j++] = ' ';
        } else {
            processed_line[j++] = line[i];
        }
    }
    processed_line[j] = '\0';

    token = strtok(processed_line, " \t\r\n\a");
    while (token != NULL)
    {
        tokens[position] = strdup(token);
        position++;

        if (position >= bufsize)
        {
            bufsize += 64;
            tokens = realloc(tokens, bufsize * sizeof(char*));
            if (!tokens)
            {
                fprintf(stderr, "shell: allocation error\n");
                exit(EXIT_FAILURE);
            }
        }

        token = strtok(NULL, " \t\r\n\a");
    }
    tokens[position] = NULL;
    free(processed_line);
    return tokens;
}
