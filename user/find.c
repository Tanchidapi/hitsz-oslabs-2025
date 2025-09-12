#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fs.h"
#include "user/user.h"

void find(char *path, char *name){
    int fd;
    char *p, buf[512];
    struct stat st;
    struct dirent dir;
    if((fd = open(path, 0)) < 0){
        fprintf(2, "error: fail to open %s\n", path);
        exit(1);
    }
    if(fstat(fd, &st) < 0){
        fprintf(2, "error: fail to get status\n");
        close(fd);
        exit(1);
    }
    switch (st.type)
    {
    case T_FILE:
        p = path + strlen(path);
        while(p >= path && *p != '/') p--;
        p++;
        if(strcmp(p, name) == 0){
            printf("%s\n", path);
        }
        break;
    case T_DIR:
        if(strlen(path) + 1 + DIRSIZ + 1 > sizeof(buf)){
            fprintf(2, "error: path too long\n");
            exit(1);
        }
        strcpy(buf, path);
        p = buf + strlen(buf);
        *p++ = '/';
        while((read(fd, &dir, sizeof(dir))) == sizeof(dir)){
            if( dir.inum == 0 || 
                strcmp(dir.name, ".") == 0 ||
                strcmp(dir.name, "..") == 0 ) continue;
            memmove(p, dir.name, DIRSIZ);
            p[DIRSIZ] = 0;
            if(stat(buf, &st) < 0){
                fprintf(2, "error: fail to get status\n");
                continue;
            }
            if(strcmp(dir.name, name) == 0){
                    printf("%s\n", buf);
            }
            if(st.type == T_DIR){
                find(buf, name);
            }
        }
        break;
    default:
        break;
    }
    close(fd);
}

int main(int argc, char *argv[]){
    if(argc != 3){
        fprintf(2, "wrong number of args\n");
        exit(1);
    }

    char *path = argv[1];
    char *name = argv[2];
    find(path, name);
    exit(0);
}