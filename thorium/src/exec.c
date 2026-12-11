// SPDX-License-Identifier: GPL-3.0-or-later
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>
#include "exec.h"

int th_run_in(const char *dir, char *const argv[])
{
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return -1;
    }

    if (pid == 0) {
        /* TODO 1: if dir is not NULL, change into it with chdir(dir).
         * If chdir fails, perror(dir) and _exit(127).
         * Do this BEFORE execvp: the new program inherits the working directory. */
        if(dir != NULL) {
            chdir(dir);
        } 

        if(chdir(dir) == -1) {
            execvp(argv[0], argv);
            perror(argv[0]);
            _exit(127);
        }
        
    }

    int status;
    if (waitpid(pid, &status, 0) == -1) {
        perror("waitpid");
        return -1;
    }
    if (WIFEXITED(status))
        return WEXITSTATUS(status);
    return -1;
}

int th_run(char *const argv[])
{
    return th_run_in(NULL, argv);
}