#pragma once
#include <termios.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
int openpty(int* amaster, int* aslave, char* name, struct termios* termp, struct winsize* winp);
pid_t forkpty(int* amaster, char* name, struct termios* termp, struct winsize* winp);
int login_tty(int fd);
#ifdef __cplusplus
}
#endif
