/*
 * ============================================================
 *  demo5 —— 命令：--endian
 * ============================================================
 *  对应真实项目：main.c 的 cmd_endian()
 *  底层对应：util.c 的 util_get_le()
 *
 *  同样两个字节 A0 0F，按小端读是 400V，按大端读是 4097.5V。
 *  差 10 倍。这就是字节序。
 *
 *  运行： demo5_endian.exe
 */

#include <stdio.h>

int main(void)
{
    unsigned char buf[2] = { 0xA0, 0x0F };

    /* 小端：低字节在前 -> 第一个字节是"零头" */
    int le = buf[0] + buf[1] * 256;

    /* 大端：高字节在前 -> 第一个字节是"高位" */
    int be = buf[0] * 256 + buf[1];

    printf("--- 同样的两个字节，两种读法 ---\n\n");
    printf("字节：A0  0F\n");
    printf("       0xA0 = %d\n", buf[0]);
    printf("       0x0F = %d\n\n", buf[1]);

    printf("小端（低字节在前）：\n");
    printf("  %d + %d x 256 = %d + %d = %d\n",
           buf[0], buf[1], buf[0], buf[1] * 256, le);
    printf("  %d x 0.1 = %.1f V      <- 正确，正常充电电压\n\n", le, le * 0.1);

    printf("大端（高字节在前）：\n");
    printf("  %d x 256 + %d = %d + %d = %d\n",
           buf[0], buf[1], buf[0] * 256, buf[1], be);
    printf("  %d x 0.1 = %.1f V   <- 荒谬，物理上不可能\n\n", be, be * 0.1);

    printf("结论：\n");
    printf("  CAN 报文用【小端】。读反了数值差 10 倍。\n");
    printf("  测试的意义：4097V 明显不合理 -> 先怀疑解码，别急着骂桩。\n");
    return 0;
}
