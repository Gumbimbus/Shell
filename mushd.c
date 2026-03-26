/*
Filename: mushd.c
Author: Carlton Smith
Assignment: Shell Part D
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "musys.h"
#include <sys/wait.h>

void mushdPrompt();
int readLine(char buffer[], int size);
void tokenizeInput(char* line, char* tokens[], int* numTokens, int* background);

void handleSigchld(int sig);
void handleSigint(int sig);
void handleSigtstp(int sig);

volatile pid_t g_foregroundPid = 0;
volatile pid_t g_stoppedPid = 0;

int main()
{
    char line[1024];
    char* tokens[128];
    int numTokens;
    int background;

    sigset_t mask, prevMask;

    Sigemptyset(&mask);
    Sigaddset(&mask, SIGCHLD);
    Sigaddset(&mask, SIGINT);
    Sigaddset(&mask, SIGTSTP);

    Signal(SIGCHLD, handleSigchld);
    Signal(SIGINT, handleSigint);
    Signal(SIGTSTP, handleSigtstp);

    while (1) {

        mushdPrompt();

        if (!readLine(line, 1024))
            exit(0);

        tokenizeInput(line, tokens, &numTokens, &background);

        if (numTokens == 0)
            continue;

        
        if (strcmp(tokens[0], "quit") == 0)
            exit(0);

        
        if (strcmp(tokens[0], "fg") == 0) {

            if (g_stoppedPid != 0) {

                Sigprocmask(SIG_BLOCK, &mask, &prevMask);

                g_foregroundPid = g_stoppedPid;
                g_stoppedPid = 0;

                Kill(-g_foregroundPid, SIGCONT);

                Sigprocmask(SIG_SETMASK, &prevMask, NULL);

                while (g_foregroundPid != 0)
                    Sigsuspend(&prevMask);
            }

            continue;
        }

        Sigprocmask(SIG_BLOCK, &mask, &prevMask);

        pid_t pid = Fork();

        if (pid == 0) {

            Setpgid(0, 0);         
            Sigprocmask(SIG_SETMASK, &prevMask, NULL);

            Execvp(tokens[0], tokens);
            exit(1);                   
        }

        Setpgid(pid, pid);         

        if (!background) {
            g_foregroundPid = pid;
        } else {
            printf("(%d) ", pid);
            for (int i = 0; i < numTokens; i++)
                printf("%s ", tokens[i]);
            printf("&\n");
        }

        Sigprocmask(SIG_SETMASK, &prevMask, NULL);

        if (!background) {
            while (g_foregroundPid != 0)
                Sigsuspend(&prevMask);
        }
    }

    return 0;
}
/*
interrupts the program
if it has nothing do nothing
*/

void handleSigint(int sig) {
    if (g_foregroundPid != 0)
        Kill(-g_foregroundPid, SIGINT);
}
/*
stops the program
if it has no id does nothing
*/
void handleSigtstp(int sig) {
    if (g_foregroundPid != 0)
        Kill(-g_foregroundPid, SIGTSTP);
}

/* 
  Reap all child processes that have changed state.
  Prints if a job was stopped or terminated by a signal.
  Clears g_foregroundPid if the foreground job finished.
  Updates g_stoppedPid if a job was stopped.
 */
void handleSigchld(int sig)
{
    int savedErrno = errno;
    pid_t pid;
    int status;

    while ((pid = waitpid(-1, &status, WNOHANG | WUNTRACED | WCONTINUED)) > 0) {
        if (WIFEXITED(status)) {
            if (pid == g_foregroundPid)
                g_foregroundPid = 0;
        }
        else if (WIFSIGNALED(status)) {

            safePrintString("Job (");
            safePrintInt(pid);
            safePrintString(") terminated by signal ");
            safePrintInt(WTERMSIG(status));
            safePrintString("\n");

            if (pid == g_foregroundPid)
                g_foregroundPid = 0;
        }

        else if (WIFSTOPPED(status)) {

            safePrintString("Job (");
            safePrintInt(pid);
            safePrintString(") stopped by signal ");
            safePrintInt(WSTOPSIG(status));
            safePrintString("\n");

            g_stoppedPid = pid;

            if (pid == g_foregroundPid)
                g_foregroundPid = 0;
        }
    }
   errno = savedErrno;
}

/* 
Prints shell prompt 
*/
void mushdPrompt() {
    printf("mushd> ");
    fflush(stdout);
}

/* 
Reads one line of input
Reads a line of input from the buffer
If exceeds capacity ignores extra characters 
*/
int readLine(char buffer[], int size) {
    if (fgets(buffer, size, stdin) == NULL)
        return 0;

    size_t len = strlen(buffer);

    if (len > 0 && buffer[len - 1] != '\n') {
        int c;
        while ((c = getchar()) != '\n' && c != EOF);
    }

    return 1;
}


/* 
Tokenizes input and checks for background job 
*/
void tokenizeInput(char* line, char* tokens[], int* numTokens, int* background){
    *numTokens = 0;
    *background = 0;

    char* token = strtok(line, " \t\n");

    while (token != NULL && *numTokens < 127) {
        tokens[(*numTokens)++] = token;
        token = strtok(NULL, " \t\n");
    }

    tokens[*numTokens] = NULL;

    if (*numTokens > 0 &&
        strcmp(tokens[*numTokens - 1], "&") == 0) {

        *background = 1;
        tokens[*numTokens - 1] = NULL;
        (*numTokens)--;
    }
}