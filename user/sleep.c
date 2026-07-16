#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int main(int argc, char *argv[]) {
    // 检查用户输入参数的数量
    if (argc != 2) {
        fprintf(2, "Usage: sleep <ticks>\n");
        exit(1);
    }

    // 将字符串参数转换为整数
    int ticks = atoi(argv[1]);

    // 调用系统提供的 sleep 函数
    sleep(ticks);

    exit(0);
}