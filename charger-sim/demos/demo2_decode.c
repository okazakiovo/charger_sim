/*
 * ============================================================
 *  demo2 —— 命令：--decode（字节 -> 物理值）
 * ============================================================
 *  对应真实项目：main.c 的 cmd_decode() + codec.c 的 codec_get()
 *
 *  输入的 8 个字节，每个字段按"起点 + 长度"切出来，
 *  再乘分辨率，变成人看得懂的电压电流。
 *
 *  运行： demo2_decode.exe
 */

#include <stdio.h>

/* 一个字段需要知道：名字、从第几字节开始、占几字节、分辨率、单位 */
typedef struct {
    const char *name;
    int    start;
    int    len;
    double res;
    const char *unit;
} Field;

/*
 * 核心函数：从 buf 里取出一个字段，换算成物理值
 *
 * 【小端的写法】
 *   i=0 时，raw += buf[start+0] * 1
 *   i=1 时，raw += buf[start+1] * 256
 * 这就是"低字节在前"。
 */
double decode(const unsigned char *buf, const Field *f)
{
    int i;
    int raw = 0;

    for (i = 0; i < f->len; i++) {
        raw = raw + buf[f->start + i] * (1 << (8 * i));
    }

    return raw * f->res;
}

int main(void)
{
    /* 一帧 BCL 报文的原始字节 */
    unsigned char buf[8] = { 0xA0, 0x0F, 0xE2, 0x04, 0x01, 0x05, 0x1E, 0x00 };

    /* BCL 的字段表：这就是"协议规定" */
    Field fields[5] = {
        { "req_volt",  0, 2, 0.1, "V"   },
        { "req_curr",  2, 2, 0.1, "A"   },
        { "mode",      4, 1, 1.0, ""    },
        { "status",    5, 1, 1.0, ""    },
        { "total_min", 6, 2, 1.0, "min" }
    };

    int i;

    printf("--- --decode：把 8 个字节翻译成人话 ---\n\n");
    printf("输入字节：");
    for (i = 0; i < 8; i++) {
        printf("%02X ", buf[i]);
    }
    printf("\n\n");

    printf("%-12s %-8s %-8s %-10s %s\n", "字段", "起点", "长度", "原始值", "物理值");
    printf("----------------------------------------------------------\n");

    for (i = 0; i < 5; i++) {
        int k;
        int raw = 0;

        /* 为了显示"原始值"，再算一遍（真实项目里 codec_dump 也是这么干的） */
        for (k = 0; k < fields[i].len; k++) {
            raw = raw + buf[fields[i].start + k] * (1 << (8 * k));
        }

        printf("%-12s %-8d %-8d %-10d %.3f %s\n",
               fields[i].name,
               fields[i].start,
               fields[i].len,
               raw,
               decode(buf, &fields[i]),
               fields[i].unit);
    }

    printf("\n公式：物理值 = 原始值 x 分辨率\n");
    printf("  4000 x 0.1 = 400.0 V\n");
    printf("  1250 x 0.1 = 125.0 A\n");
    return 0;
}
