#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int main(int argc, char *argv[]) {

    int p1[2]; // 父进程到子进程 (发 ping)
    int p2[2]; // 子进程到父进程 (发 pong)

    if(pipe(p1) < 0 || pipe(p2) < 0) {
        fprintf(2, "pipe failed\n");
        exit(1);
    }

    char buffer[1]; 

    int pid = fork();

    if (pid < 0) {
        fprintf(2, "fork failed\n");
        exit(1);
    } 
    else if (pid == 0) {
        // 子进程，读父进程发的 ping
        read(p1[0], buffer, 1);
        
        // 打印字符串
        printf("%d: received ping\n", getpid());
        
        // 发 pong 给父进程
        write(p2[1], "o", 1);
        
        exit(0); 
    } 
    else {
        // 父进程，发 ping 给子进程
        write(p1[1], "i", 1);
        
        // 等待子进程发 pong 回来
        read(p2[0], buffer, 1);
        
        // 打印字符串
        printf("%d: received pong\n", getpid());
        
        exit(0); 
    }
}