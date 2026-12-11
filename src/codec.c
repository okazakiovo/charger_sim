/* ==========================================================================
 * codec.c —— 编解码：物理值 <-> 8 字节报文字节
 *
 *   编码：raw   = (value - offset) / res   （四舍五入）
 *   解码：value = (double)raw * res + offset
 * ========================================================================== */

#include "codec.h"
#include "util.h"

#include <stdio.h>
#include <string.h>

void codec_zero(const MsgDef *m, uint8_t *buf)
{
    int n = CAN_MAX_DLC;      /* 默认清 8 个字节 */

    /* 只有当 dlc 是 1~7 这种"短报文"时，才少清几个字节 */
    if (m != NULL && m->dlc > 0 && m->dlc < CAN_MAX_DLC) {
        n = m->dlc;
    }

    memset(buf, 0, (size_t)n);
}

/* ========================================================================
 * codec_set —— 编码：物理值 -> 字节
 * ======================================================================== */
int codec_set(const MsgDef *m, uint8_t *buf, const char *field, double value)
{
    int idx;                /* 字段在报文里的下标 */
    const FieldDef *f;      /* 指向那个字段的定义 */
    double raw_f;           /* 还没取整的原始值 */
    uint32_t raw;           /* 取整后的原始值 */
    uint32_t limit;         /* 这个字段能装下的最大值 */

    /* ---- 第 1 步：按名字找到字段 ---- */
    idx = proto_field_index(m, field);
    if (idx < 0) {
        /* 报文里没有这个名字的字段。
         * 这是"编程错误"：要么调用方写错了名字，要么表里漏了这个字段。 */
        return -1;
    }
    f = &m->fields[idx];

    /* ---- 第 2 步：检查分辨率配置是否合法 ---- */
    if (f->res <= 0.0) {
        return -1;
    }

    /* ---- 第 3 步：核心公式（编码方向） ---- */
    raw_f = (value - f->offset) / f->res;

    /* 负值在这个简化协议里不出现，统一夹到 0。 */
    if (raw_f < 0.0) {
        raw_f = 0.0;
    }

    /*
     * 字段能表示的最大值：len 个字节全 1。
     * len >= 4 时不能写 1u << 32（移位次数越界，未定义行为），直接给最大值。
     */
    if (f->len >= 4) {
        limit = 0xFFFFFFFFu;
    } else {
        limit = (1u << (8 * f->len)) - 1u;
    }

    /* ---- 第 4 步：范围检查（字段容量，不是协议合理范围） ---- */
    if (raw_f > (double)limit) {
        return -2;
    }

    /* ---- 第 5 步：四舍五入后写入 ---- */
    raw = (uint32_t)(raw_f + 0.5);

    /*
     * 把整数按小端写进缓冲区。
     * util_put_le 在 util.c 里，就是几个移位和掩码，很朴素。
     */
    util_put_le(buf, f->start, f->len, raw);
    return 0;
}

/* ========================================================================
 * codec_get —— 解码：字节 -> 物理值
 * ======================================================================== */
int codec_get(const MsgDef *m, const uint8_t *buf, const char *field, double *value)
{
    int idx;
    const FieldDef *f;
    uint32_t raw;

    /* ---- 第 1 步：找字段 ---- */
    idx = proto_field_index(m, field);
    if (idx < 0) {
        return -1;
    }
    f = &m->fields[idx];

    /* ---- 第 2 步：按小端从字节里取出整数 ---- */
    raw = util_get_le(buf, f->start, f->len);

    if (value != NULL) {
        *value = (double)raw * f->res + f->offset;
    }

    return 0;
}

void codec_dump(const MsgDef *m, const uint8_t *buf)
{
    int i;

    if (m == NULL) {
        return;
    }

    /* 逐个字段：取字节 -> 拼整数 -> 乘分辨率 -> 打印 */
    for (i = 0; i < m->field_count; ++i) {

        /* 让 f 指向第 i 个字段。 */
        const FieldDef *f = &m->fields[i];

        /* 第 1 步：从 buf 里取出这个字段的原始整数。 */
        uint32_t raw = util_get_le(buf, f->start, f->len);

        /* 第 2 步：原始整数 -> 物理值。 */
        double value = (double)raw * f->res + f->offset;

        /* 第 3 步：打印一行，五列对齐。 */
        printf("  %-12s byte[%d] len=%d  raw=%-6u  value=%10.3f %s\n",
               f->name, f->start, f->len, (unsigned)raw, value, f->unit);
    }
}
