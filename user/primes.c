#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

// 递归函数，每个进程代表流水线上的一级
void run_prime(int pleft[2]) {
    int p;
    
    // 当前只从左边读数，先把左边的写端关掉
    close(pleft[1]); 

    // 尝试接第一个数。如果接不到说明上游没数字了，直接结束
    if (read(pleft[0], &p, sizeof(p)) != sizeof(p)) {
        close(pleft[0]);
        exit(0);
    }

    // 接到的第一个数字一定是素数，直接打印
    printf("prime %d\n", p);

    // 准备建一根通往右边下一级的水管
    int pright[2];
    pipe(pright);

    // 创建下一级流水
    int pid = fork();

    if (pid == 0) {
        // 子进程去下一级流水线，不再需要左边的流水了，关掉
        close(pleft[0]); 
        // 进入下一级的循环
        run_prime(pright);
    } else {
        // 父进程留在当前流水级，当过滤器，关掉读端
        close(pright[0]); 
        
        int n;
        // 不断从左边接数
        while (read(pleft[0], &n, sizeof(n)) == sizeof(n)) {
            // 如果不是目前数字的倍数，就给右边的流水，传给下一个人
            if (n % p != 0) {
                write(pright[1], &n, sizeof(n));
            }
        }
        
        close(pleft[0]); 
        close(pright[1]); 
        
        // 必须等右边的子进程全部结束，父进程才能结束
        wait(0); 
        exit(0);
    }
}

int main(int argc, char *argv[]) {
    // 主进程准备第一根水管
    int p[2];
    pipe(p);

    int pid = fork();
    if (pid == 0) {
        // 子进程开启流水线
        run_prime(p);
    } else {
        // 主进程只负责流入数字
        close(p[0]); // 主进程不读水管，关掉
        for (int i = 2; i <= 35; i++) {
            write(p[1], &i, sizeof(i));
        }
        close(p[1]); // 输入完了，关掉写端，告诉下游结束了
        
        wait(0); // 主进程必须等整条流水线全部结束
        exit(0);
    }
    return 0;
}