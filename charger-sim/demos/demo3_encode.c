/*
 * ============================================================
 *  demo3 —— 命令：--encode（物理值 -> 字节）
 * ============================================================
 *  对应真实项目：main.c 的 cmd_encode() + codec.c 的 codec_set()
 *
 *  demo2 的反向操作：给她电压电流，算出 8 个字节。
 *
 *  运行： demo3_encode.exe
 */

#include <stdio.h>

/* 字段定义 + 这次要填的值 */
typedef struct {
    const char *name;
    int    start;
    int    len;
    double res;
    double value;      /* 要编码进去的物理值 */
    const char *unit;
} Field;

/*
 * 核心函数：把一个字段的物理值，编码进 buf
 *
 * 两个公式：
 *   1) 原始整数 = 物理值 / 分辨率
 *   2) 按小端写进去：低字节在前
 */
void encode(unsigned char *buf, const Field *f)
{
    int raw;
    int i;

    /* 公式 1：物理值 -> 原始整数（+0.5 是为了四舍五入） */
    raw = (int)(f->value / f->res + 0.5);

    printf("  %-12s %8.2f %s  /  %.1f  =  %-6d", f->name, f->value, f->unit, f->res, raw);

    /* 公式 2：按小端写进 buf */
    for (i = 0; i < f->len; i++) {
        buf[f->start + i] = (unsigned char)((raw >> (8 * i)) & 0xFF);
    }

    printf("  ->  buf[%d..%d] =", f->start, f->start + f->len - 1);
    for (i = 0; i < f->len; i++) {
        printf(" %02X", buf[f->start + i]);
    }
    printf("\n");
}

int main(void)
{
    unsigned char buf[8] = { 0 };

    /* 这次要编码的内容：400V / 125A / 恒流 */
    Field fields[5] = {
        { "req_volt",  0, 2, 0.1, 400.0, "V"   },
        { "req_curr",  2, 2, 0.1, 125.0, "A"   },
        { "mode",      4, 1, 1.0,   1.0, ""    },
        { "status",    5, 1, 1.0,   5.0, ""    },
        { "total_min", 6, 2, 1.0,  30.0, "min" }
    };

    int i;

    printf("--- --encode：把物理值塞进 8 个字节 ---\n\n");
    printf("%-14s %s\n", "字段", "计算过程");
    printf("------------------------------------------------------------------\n");

    for (i = 0; i < 5; i++) {
        encode(buf, &fields[i]);
    }

    printf("\n最终 8 个字节：");
    for (i = 0; i < 8; i++) {
        printf("%02X ", buf[i]);
    }
    printf("\n");
    printf("\n拿 demo2 解一遍，就能还原出 400.0V / 125.0A。\n");
    return 0;
}
