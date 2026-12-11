/*
 * ============================================================
 *  demo4 —— 命令：--run normal（跑一次完整充电）
 * ============================================================
 *  对应真实项目：simulate.c 的 run_normal()
 *
 *  干的事：按时间顺序"发"几帧报文，打印时间线，
 *          最后检查充电桩的输出有没有跟上电池的需求。
 *
 *  注意：为了简单，这里的 8 个字节是直接写死的。
 *        真实项目里是 demo3 的 encode() 算出来的。
 *
 *  运行： demo4_run.exe
 */

#include <stdio.h>

/* 一帧报文：什么时候、谁发的、叫什么、8 个字节长什么样 */
typedef struct {
    int    t_ms;              /* 时间（毫秒） */
    const char *name;         /* 报文名 */
    char   from;              /* 谁发的：'C' 充电机，'B' BMS */
    unsigned char data[8];    /* 8 个字节 */
} Frame;

int main(void)
{
    /*
     * 准备 5 帧报文（真实项目里有 9 帧，这里精简）。
     *
     * BHM 的 4C 1D = 0x1D4C = 7500，x0.1 = 750.0V
     * BCL 的 A0 0F = 0x0FA0 = 4000，x0.1 = 400.0V
     *         E2 04 = 0x04E2 = 1250，x0.1 = 125.0A
     */
    Frame frames[5] = {
        {    0, "CHM", 'C', { 0x01, 0, 0, 0, 0, 0, 0, 0 } },
        {  250, "BHM", 'B', { 0x01, 0x4C, 0x1D, 0, 0, 0, 0, 0 } },
        { 1500, "BCL", 'B', { 0xA0, 0x0F, 0xE2, 0x04, 0x01, 0, 0, 0 } },
        { 1550, "CCS", 'C', { 0xA0, 0x0F, 0xE2, 0x04, 0, 0, 0, 0 } },
        { 1600, "CST", 'C', { 0x01, 0, 0, 0, 0, 0, 0, 0 } }
    };

    int n = 5;
    int i, k;

    printf("--- --run normal：按时间顺序演一遍 ---\n\n");

    /* ① 发报文：打印时间线 */
    for (i = 0; i < n; i++) {
        printf("[%3d.%03ds] %c -> %c   %-3s  ",
               frames[i].t_ms / 1000,
               frames[i].t_ms % 1000,
               frames[i].from,
               (frames[i].from == 'C') ? 'B' : 'C',
               frames[i].name);

        for (k = 0; k < 8; k++) {
            printf("%02X ", frames[i].data[k]);
        }
        printf("\n");
    }

    /* ② 检查：拿 BCL（电池需求）和 CCS（桩输出）比 */
    printf("\n-- checkpoints --\n");

    {
        /* BCL 的电压：buf[0] + buf[1]*256，再 x0.1 */
        double bcl_v = (frames[2].data[0] + frames[2].data[1] * 256) * 0.1;
        double bcl_a = (frames[2].data[2] + frames[2].data[3] * 256) * 0.1;
        double ccs_v = (frames[3].data[0] + frames[3].data[1] * 256) * 0.1;
        double ccs_a = (frames[3].data[2] + frames[3].data[3] * 256) * 0.1;

        printf("  电池需求 BCL：%.1f V / %.1f A\n", bcl_v, bcl_a);
        printf("  桩的输出 CCS：%.1f V / %.1f A\n", ccs_v, ccs_a);

        if (ccs_v == bcl_v && ccs_a == bcl_a) {
            printf("  [ OK ] CCS follows BCL\n");
            printf("\nRESULT: PASS\n");
        } else {
            printf("  [FAIL] 桩没跟上电池需求！\n");
            printf("\nRESULT: FAIL\n");
            return 1;
        }
    }

    return 0;
}
