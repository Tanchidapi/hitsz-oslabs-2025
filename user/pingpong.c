#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#define PINGPONG 4

int main(int argc, char *argv[]) {
    if(argc != 1){
        fprintf(2, "wrong number of args!\n");
        exit(1);
    }

    int fd1[2], fd2[2], pid; // 1 for child, 2 for father
    int buf;

    if(pipe(fd1) < 0 || pipe(fd2) < 0){
        fprintf(2, "error: fail to create a pipe!\n");
        exit(1);
    }
    if(fork() == 0){
        // child
        pid = getpid();
        close(fd2[1]);
        if(read(fd2[0], &buf, PINGPONG) != PINGPONG){
            fprintf(2, "error: child fail to read\n");
            exit(1);
        }
        close(fd2[0]);
        printf("%d: received ping from pid %d\n", pid, buf);
        close(fd1[0]);
        if(write(fd1[1], &pid, PINGPONG) != PINGPONG){
            fprintf(2, "error: child fail to write\n");
            exit(1);
        }
        close(fd1[1]);
        exit(0);
    } else{
        // father
        pid = getpid();
        int status;
        close(fd2[0]);
        if(write(fd2[1], &pid, PINGPONG) != PINGPONG){
            fprintf(2, "error: father fail to write\n");
            exit(1);
        }
        close(fd2[1]);
        wait(&status);
        close(fd1[1]);
        if(read(fd1[0], &buf, PINGPONG) != PINGPONG){
            fprintf(2, "error: father fail ro read\n");
            exit(1);
        }
        close(fd1[0]);
        printf("%d: received pong from pid %d\n", pid, buf);
        exit(0);
    }
}