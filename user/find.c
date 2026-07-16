#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fs.h"

// 从完整路径中提取最后的文件名
char* fmtname(char *path) {
    char *p;
    // 从字符串末尾向前遍历，寻找最后一个 '/' 字符
    for(p = path + strlen(path); p >= path && *p != '/'; p--)
        ;
    p++; // 指向 '/' 的下一个字符，即文件名起始位置
    return p;
}

// 在指定路径 path 下查找目标文件 target
void find(char *path, char *target) {
    char buf[512], *p;
    int fd;
    struct dirent de; // 目录项结构体
    struct stat st;   // 文件状态结构体

    // 打开给定路径，获取文件描述符
    if((fd = open(path, 0)) < 0){
        fprintf(2, "find: cannot open %s\n", path);
        return;
    }

    // 获取对应的 inode 状态信息
    if(fstat(fd, &st) < 0){
        fprintf(2, "find: cannot stat %s\n", path);
        close(fd);
        return;
    }

    // 根据文件类型进行分支处理
    switch(st.type){
    case T_FILE: // 当前路径是一个普通文件
        // 比较当前文件名是否与目标文件名匹配
        if(strcmp(fmtname(path), target) == 0){
            printf("%s\n", path); // 匹配成功，打印完整路径
        }
        break;

    case T_DIR: // 当前路径是一个目录
        // 检查缓冲区是否足够容纳拼接后的新路径
        if(strlen(path) + 1 + DIRSIZ + 1 > sizeof buf){
            printf("find: path too long\n");
            break;
        }
        
        // 将当前目录路径拷贝到缓冲区，并在末尾追加 '/'
        strcpy(buf, path);
        p = buf + strlen(buf);
        *p++ = '/';

        // 循环读取目录文件中的每一个目录项
        while(read(fd, &de, sizeof(de)) == sizeof(de)){
            // inum 为 0 表示该目录项为空闲或者已删除，跳过
            if(de.inum == 0)
                continue;

            // 跳过当前目录 "." 和父目录 ".."，否则会导致无限递归，撑爆进程的调用栈
            if(strcmp(de.name, ".") == 0 || strcmp(de.name, "..") == 0)
                continue;

            // 拼接出子文件/子目录的完整路径
            memmove(p, de.name, DIRSIZ);
            p[DIRSIZ] = 0; // 确保字符串以 null 结尾

            // 递归调用 find 进入下一层查找
            find(buf, target);
        }
        break;
    }
    
    // 释放资源，关闭文件描述符
    close(fd);
}

int main(int argc, char *argv[]) {
    // 检查命令行参数个数。期望用法：find <起始目录> <目标文件名>
    if(argc != 3){
        fprintf(2, "Usage: find <path> <filename>\n");
        exit(1);
    }

    find(argv[1], argv[2]);
    exit(0);
}