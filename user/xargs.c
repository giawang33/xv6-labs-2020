#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/param.h" 

int main(int argc, char *argv[]) {
    // 如果只敲了 xargs，不带后面要执行的命令，直接退出
    if (argc < 2) {
        fprintf(2, "Usage: xargs <command> [args...]\n");
        exit(1);
    }

    char *xargs_argv[MAXARG]; // 拼装目标命令参数的数组
    int xargs_argc = 0;       // 记录当前拼装了多少个参数

    // 初始化参数数组,把 xargs 后面的初始命令和参数先复制过来
    for (int i = 1; i < argc; i++) {
        xargs_argv[xargs_argc] = argv[i];
        xargs_argc++;
    }

    char buf[512]; // 暂存从标准输入读到的一行字符
    int p = 0;     // buf 的索引指针
    char ch;       // 每次读取一个字符

    // 从标准输入逐字符读取
    while (read(0, &ch, 1) > 0) {
        // 如果遇到了空格或者换行符，说明一个参数或一行已经读完了
        if (ch == ' ' || ch == '\n') {
            buf[p] = '\0'; // 字符串必须以 \0 结尾

            // 把刚才提取出来的这个单词或路径，挂到参数数组的末尾
            xargs_argv[xargs_argc] = malloc(strlen(buf) + 1);
            strcpy(xargs_argv[xargs_argc], buf);
            xargs_argc++;

            // 重置 buf 指针，准备接下一个单词
            p = 0; 

            // 如果碰到的是换行符 \n，说明这一行拼接完毕
            if (ch == '\n') {
                xargs_argv[xargs_argc] = 0; 

                if (fork() == 0) {
                    // 子进程负责执行
                    exec(xargs_argv[0], xargs_argv);
                    // 如果 exec 失败，打印错误并退出子进程
                    fprintf(2, "exec %s failed\n", xargs_argv[0]);
                    exit(1);
                } else {
                    // 父进程等待子进程
                    wait(0);
                    
                    // 这一行执行完了，把刚才追加的参数清掉，只保留初始的命令
                    xargs_argc = argc - 1; 
                }
            }
        } else {
            // 如果是普通的字母/字符，就存进 buffer 里暂存
            buf[p++] = ch;
        }
    }

    exit(0);
}