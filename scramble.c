
/* gcc scramble.c ./lib/linenoise.c -o scramble */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "./lib/linenoise.h"

#define PROMPT "$ "
#define HISTORY_LENGTH 1024
#define MAX_ARGS 1024
#define PATH_MAX 4096

char CWD[PATH_MAX];
char PREV_CWD[PATH_MAX];


int s_read(char *input, char **args, int max_args)
{
    int i = 0;

    // Split the string into tokens using spaces and tabs
    char *token = strtok(input, " \t");

    // Keep extracting until there are no more tokens or args is full
    while (token != NULL && i < (max_args - 1))
    {
        args[i++] = token;
        token = strtok(NULL, " \t");
    }

    args[i] = NULL;
    return i;
}


int s_execute(char *cmd, char **cmd_args)
{
    fprintf(stdout, "Executing `%s`!\n", cmd);

    int status;
    pid_t pid;

    pid = fork();

    if (pid < 0)
    {
        fprintf(stderr, "Could not execute\n");
        return -1;
    }

    if (pid == 0)
    {
        execvp(cmd, cmd_args);
        perror("execvp");
        exit(EXIT_FAILURE);
    }
    else
    {
        if (waitpid(pid, &status, 0) != pid)
        {
            fprintf(stderr, "could not wait for kiddo\n");
            return -1;
        }
    }

    return 0;
}


typedef enum Builtin
{
    CD,
    PWD,
    INVALID
} Builtin;


void builtin_impl_cd(char **args, size_t n_args);
void builtin_impl_pwd(char **args, size_t n_args);
void refresh_cwd(void);


void (*BUILTIN_TABLE[])(char **args, size_t n_args) = {
    [CD] = builtin_impl_cd,
    [PWD] = builtin_impl_pwd,
};


Builtin builtin_code(char *cmd)
{
    if (strcmp(cmd, "cd") == 0)
    {
        return CD;
    }
    else if (strcmp(cmd, "pwd") == 0)
    {
        return PWD;
    }
    else
    {
        return INVALID;
    }
}


int is_builtin(char *cmd)
{
    return builtin_code(cmd) != INVALID;
}


void s_execute_builtin(char *cmd, char **args, size_t n_args)
{
    BUILTIN_TABLE[builtin_code(cmd)](args, n_args);
}


void builtin_impl_cd(char **args, size_t n_args)
{
    // If no directory is provided, go to the user's home directory
    if (n_args == 0)
    {
        args[0] = getenv("HOME");

        if (args[0] == NULL)
        {
            fprintf(stderr, "cd: HOME not set\n");
            return;
        }
    }
    else if (n_args > 1)
    {
        fprintf(stderr, "cd: too many arguments\n");
        return;
    }

    // Determine destination directory
    char *destination = args[0];

    // Handle cd -
    if (strcmp(destination, "-") == 0)
    {
        if (PREV_CWD[0] == '\0')
        {
            fprintf(stderr, "cd: previous directory not set\n");
            return;
        }

        destination = PREV_CWD;
    }

    // Store the current directory before changing it
    char old_cwd[PATH_MAX];

    if (getcwd(old_cwd, sizeof(old_cwd)) == NULL)
    {
        perror("cd: getcwd");
        return;
    }

    // Change directory
    if (chdir(destination) != 0)
    {
        perror("cd");
        return;
    }

    // Update previous and current working directories
    strcpy(PREV_CWD, old_cwd);
    refresh_cwd();

    // Print the new directory when using cd -
    if (strcmp(args[0], "-") == 0)
    {
        printf("%s\n", CWD);
    }
}


void builtin_impl_pwd(char **args, size_t n_args)
{
    (void)args;
    (void)n_args;

    fprintf(stdout, "%s\n", CWD);
}


void refresh_cwd(void)
{
    if (getcwd(CWD, sizeof(CWD)) == NULL)
    {
        perror("getcwd");
        CWD[0] = '\0';
    }
}


int main(void)
{
    refresh_cwd();

    // REPL input
    if (!linenoiseHistorySetMaxLen(HISTORY_LENGTH))
    {
        fprintf(stderr, "Could not set linenoise history");
        exit(1);
    }

    char *line;
    char *args[MAX_ARGS];

    while ((line = linenoise(PROMPT)) != NULL)
    {
        // Read step
        int args_read = s_read(line, args, MAX_ARGS);

        fprintf(stdout, "read %d args\n", args_read);

        for (int i = 0; i < args_read; i++)
        {
            fprintf(stdout, "arg[%d] = %s\n", i, args[i]);
        }

        // Skip empty lines
        if (args_read == 0)
        {
            linenoiseFree(line);
            continue;
        }

        char *cmd = args[0];
        char **cmd_args = args;

        if (is_builtin(cmd))
        {
            s_execute_builtin(cmd, (cmd_args + 1), args_read - 1);
        }
        else
        {
            s_execute(cmd, cmd_args);
        }

        linenoiseHistoryAdd(line);
        linenoiseFree(line);
    }

    return 0;
}
