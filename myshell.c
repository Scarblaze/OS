#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <sys/wait.h>
#include <signal.h>
#include <stdlib.h>

#define CMD_MAX 15
#define ARG_MAX 20

typedef enum {
    CMD_SIMPLE,
    CMD_PARALLEL,
    CMD_SEQUENTIAL,
    CMD_REDIRECT
} CommandType;

typedef struct ip
{
    char *text;
} ipLine;

typedef struct cmd
{
    char *opFile;
    char *args[ARG_MAX];
    int argc;
} Command;

void parseInput(Command *cmd, ipLine input)
{
    cmd->opFile = NULL;
    cmd->argc = 0;
    char *block = input.text;
    char *segment;
    for (segment = strsep(&block, " \t\n"); segment != NULL; segment = strsep(&block, " \t\n"))
    {
        if (*segment != '\0')
        {
            if (cmd->argc < ARG_MAX - 1)
            {
                cmd->args[cmd->argc++] = segment;
            }
        }
    }
    cmd->args[cmd->argc] = NULL;
}

void executeCommand(Command cmd)
{
    if (cmd.argc != 0)
    {
        if (strcmp(cmd.args[0], "cd") == 0)
        {
            if (cmd.argc < 2)
            {
                printf("Shell: Incorrect command\n");
            }
            else
            {
                if (chdir(cmd.args[1]) != 0)
                {
                    perror("Shell");
                }
            }
        }
        else
        {
            pid_t procID = fork();
            if (procID == 0)
            {
                signal(SIGINT, SIG_DFL);
                signal(SIGTSTP, SIG_DFL);
                if (cmd.opFile)
                {
                    int fd = open(cmd.opFile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                    if (fd < 0)
                    {
                        perror("Shell");
                        exit(1);
                    }
                    dup2(fd, STDOUT_FILENO);
                    close(fd);
                }
                if (execvp(cmd.args[0], cmd.args) < 0)
                {
                    printf("Shell: Incorrect command\n");
                    exit(1);
                }
            }
            else if (procID > 0)
            {
                wait(NULL);
            }
            else
            {
                perror("Shell: fork failed");
            }
        }
    }
}

char *noWhiteSpaces(char *str)
{
    while (isspace((unsigned char)*str))
    {
        str++;
    }
    if (*str == 0)
    {
        return str;
    }
    char *end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end))
    {
        end--;
    }
    end[1] = '\0';
    return str;
}

void executeParallelCommands(ipLine input)
{
    char *line = input.text;
    int cnt = 0;
    char *commands[CMD_MAX];
    char *segment;
    for (segment = strsep(&line, "&&"); segment != NULL && cnt < CMD_MAX; segment = strsep(&line, "&&"))
    {
        segment = noWhiteSpaces(segment);
        if (strlen(segment) > 0)
        {
            commands[cnt++] = segment;
        }
    }

    pid_t procIDs[cnt];
    for (int i = 0; i < cnt; i++)
    {
        Command cmd;
        char *tempString = strdup(commands[i]);
        ipLine tmp = {tempString};
        parseInput(&cmd, tmp);
        if (cmd.argc != 0)
        {

            if (strcmp(cmd.args[0], "cd") == 0)
            {
                if (cmd.argc < 2)
                {
                    printf("Shell: Incorrect command\n");
                }
                else
                {
                    if (chdir(cmd.args[1]) != 0)
                    {
                        perror("Shell");
                    }
                }
                free(tempString);
                continue;
            }
            procIDs[i] = fork();
            if (procIDs[i] == 0)
            {
                signal(SIGINT, SIG_DFL);
                signal(SIGTSTP, SIG_DFL);
                if (execvp(cmd.args[0], cmd.args) < 0)
                {
                    printf("Shell: Incorrect command\n");
                    exit(1);
                }
            }
            free(tempString);
        }
        else
        {
            free(tempString);
        }
    }
    for (int i = 0; i < cnt; i++)
    {
        waitpid(procIDs[i], NULL, 0);
    }
}

void executeSequentialCommands(ipLine input)
{
    char *line = input.text;
    char *command;
    for (command = strsep(&line, "##"); command != NULL; command = strsep(&line, "##"))
    {
        command = noWhiteSpaces(command);
        if (strlen(command) != 0)
        {
            Command cmd;
            char *tempString = strdup(command);
            ipLine tmp = {tempString};
            parseInput(&cmd, tmp);
            executeCommand(cmd);
            free(tempString);
        }
    }
}

void executeCommandRedirection(ipLine input)
{
    char *line = input.text;
    char *left = strsep(&line, ">");
    char *right = line;
    if (!left || !right)
    {
        printf("Shell: Incorrect command\n");
        return;
    }
    left = noWhiteSpaces(left);
    right = noWhiteSpaces(right);
    if (strlen(left) == 0 || strlen(right) == 0)
    {
        printf("Shell: Incorrect command\n");
        return;
    }

    Command cmd;
    char *tempString = strdup(left);
    ipLine tmp = {tempString};
    parseInput(&cmd, tmp);
    cmd.opFile = right;
    executeCommand(cmd);
    free(tempString);
}

int main()
{
    signal(SIGINT, SIG_IGN);
    signal(SIGTSTP, SIG_IGN);

    size_t len = 0;
    char *line = NULL;
    int flag = 0;
    do
    {
        char cwd[1024];
        if (getcwd(cwd, sizeof(cwd)) != NULL)
        {
            printf("%s$", cwd);
        }
        else
        {
            printf("myshell$");
        }
        if (getline(&line, &len, stdin) == -1)
        {
            printf("\n");
            flag = 1;
        }
        else
        {
            ipLine input;
            input.text = line;
            input.text[strcspn(input.text, "\n")] = 0;
            char *trimInput = noWhiteSpaces(input.text);
            if (strlen(trimInput) != 0)
            {

                if (strcmp(trimInput, "exit") == 0)
                {
                    printf("Exiting shell...\n");
                    flag = 1;
                }
                else
                {
                    char *parallel = strstr(trimInput, "&&");
                    char *sequential = strstr(trimInput, "##");
                    char *redirect = strstr(trimInput, ">");
                    
                    CommandType choice; 
                    
                    if (parallel)
                    {
                        choice = CMD_PARALLEL;
                    }
                    else if (sequential)
                    {
                        choice = CMD_SEQUENTIAL;
                    }
                    else if (redirect)
                    {
                        choice = CMD_REDIRECT;
                    }
                    else
                    {
                        choice = CMD_SIMPLE;
                    }

                    switch (choice)
                    {
                    case CMD_PARALLEL:
                    {
                        ipLine tmp = {trimInput};
                        executeParallelCommands(tmp);
                        break;
                    }
                    case CMD_SEQUENTIAL:
                    {
                        ipLine tmp = {trimInput};
                        executeSequentialCommands(tmp);
                        break;
                    }
                    case CMD_REDIRECT:
                    {
                        ipLine tmp = {trimInput};
                        executeCommandRedirection(tmp);
                        break;
                    }
                    case CMD_SIMPLE:
                    default:
                    {
                        Command cmd;
                        char *tempString = strdup(trimInput);
                        ipLine tmp = {tempString};
                        parseInput(&cmd, tmp);
                        executeCommand(cmd);
                        free(tempString);
                    }
                    }
                }
            }
        }
    } while (!flag);
    free(line);
    return 0;
}