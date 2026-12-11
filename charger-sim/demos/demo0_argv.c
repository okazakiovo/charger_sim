/*
 * ============================================================
 *  demo0 —— 命令行是怎么被接收和分发的
 * ============================================================
 *  对应真实项目：main.c 的 main() 函数
 *
 *  这条 demo 说明：你敲的 "charger-sim.exe --run normal"
 *  是怎么变成 argv[0] / argv[1] / argv[2] 的。
 *
 *  运行：
 *    demo0_argv.exe
 *    demo0_argv.exe --list
 *    demo0_argv.exe --decode BCL
 *    demo0_argv.exe --run normal
 */

#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    int i;

    printf("========== 1. 操作系统给了什么 ==========\n\n");
    printf("argc = %d   （命令行被空格切成了几段）\n\n", argc);

    for (i = 0; i < argc; i++) {
        printf("  argv[%d] = \"%s\"\n", i, argv[i]);
    }

    printf("\n========== 2. 按 argv[1] 分发 ==========\n\n");

    if (argc < 2) {
        printf("没给参数  ->  打印帮助，退出码 1\n");
        return 1;
    }

    if (strcmp(argv[1], "--list") == 0) {
        printf("命中 --list   ->  去列报文（demo1）\n");
    }
    else if (strcmp(argv[1], "--decode") == 0) {
        if (argc < 3) {
            printf("--decode 后面还差一个报文名\n");
            return 1;
        }
        printf("命中 --decode ->  去解码，报文名 = \"%s\"（demo2）\n", argv[2]);
    }
    else if (strcmp(argv[1], "--run") == 0) {
        if (argc < 3) {
            printf("--run 后面还差一个场景名\n");
            return 1;
        }
        printf("命中 --run    ->  去跑场景 \"%s\"（demo4）\n", argv[2]);
    }
    else {
        printf("不认识的命令：%s\n", argv[1]);
        return 1;
    }

    printf("\n退出码 0 = 正常结束\n");
    return 0;
}
