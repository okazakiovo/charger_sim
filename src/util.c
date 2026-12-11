/* ==========================================================================
 * util.c —— 通用工具：日志、十六进制转换、小端读写
 * ========================================================================== */

#include "util.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* 打印一行普通日志：把格式串套用后输出到 stdout，再补一个换行 */
void util_log(const char *fmt, ...)
{
    va_list ap;         /* 用来逐个取可变参数的"游标" */

    va_start(ap, fmt);  /* 开始取，从 fmt 后面那个参数开始 */
    vprintf(fmt, ap);   /* v 开头的版本，接受 va_list */
    va_end(ap);         /* 收尾，必须调用 */

    printf("\n");
}

/* 打印一行错误日志：加 [ERROR] 前缀，输出到 stderr */
void util_err(const char *fmt, ...)
{
    va_list ap;

    fputs("[ERROR] ", stderr);   /* stderr 是标准错误流，总是立刻显示 */

    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);

    fputc('\n', stderr);
}

/* ========================================================================
 * 二、字节 <-> 十六进制字符串
 * ======================================================================== */

void util_hex(const uint8_t *buf, int len, char *out, int out_size)
{

    static const char *DIGITS = "0123456789ABCDEF";
    int i;
    int w = 0;      /* 当前写到 out 的第几个字符（write 指针） */

    if (out == NULL || out_size <= 0) {
        return;
    }
    out[0] = '\0';  /* 先保证是个合法的空字符串 */

    for (i = 0; i < len; ++i) {
        /*
         * 每个字节要写 3 个字符："X"、"X"、" "，再留 1 个位置给结尾的 '\0'。
         * 所以剩余空间不足时立刻停手 —— 宁可输出不全，也不能写越界。
         */
        if (w + 3 >= out_size) {
            break;
        }

        /* 除了第一个字节，前面都补一个空格分隔 */
        if (i > 0) {
            out[w++] = ' ';
        }

        out[w++] = DIGITS[(buf[i] >> 4) & 0x0F];
        out[w++] = DIGITS[buf[i] & 0x0F];

        out[w] = '\0';      /* 每写一个字节就补一次结束符，保证随时是合法字符串 */
    }
}

/* ========================================================================
 * 字符串 -> 字节数组
 * ======================================================================== */
int util_parse_hex(const char *text, uint8_t *out, int max_len)
{
    int n = 0;      /* 已经解析出几个字节 */
    int hi = -1;    /* 暂存的"高 4 位"；-1 表示当前没有待配对的高位 */
    const char *p;  /* 遍历字符串用的指针 */

    /* 三个参数都得有效，否则直接拒绝 */
    if (text == NULL || out == NULL || max_len <= 0) {
        return -1;
    }

    for (p = text; *p != '\0'; ++p) {
        char c = *p;
        int v;      /* 这个字符代表的 4 位数值（0~15） */

        /* 分隔符直接跳过，让 "A0 0F" 和 "A00F" 都能用 */
        if (c == ' ' || c == '\t' || c == ',' || c == '-') {
            continue;
        }

        if (c >= '0' && c <= '9') {
            v = c - '0';
        } else if (c >= 'a' && c <= 'f') {
            v = c - 'a' + 10;
        } else if (c >= 'A' && c <= 'F') {
            v = c - 'A' + 10;
        } else {
            return -1;      /* 出现了既不是数字也不是 a~f 的字符 */
        }

        if (hi < 0) {
            /* 这是第一次遇到半个字节，先记下来，等下一个字符来配对 */
            hi = v;
        } else {
            /* 第二个字符来了，和刚才记下的高 4 位拼成一个完整字节： */
            if (n >= max_len) {
                /* 调用方给的容量不够了。宁可报错，也绝不越界写。 */
                return -1;
            }
            out[n] = (uint8_t)((hi << 4) | v);
            n++;
            hi = -1;        /* 清空，准备接收下一个字节 */
        }
    }

    /* 循环结束时如果 hi 还留着值，说明字符个数是奇数 */
    if (hi >= 0) {
        return -1;
    }

    return n;       /* 告诉调用方解析出了几个字节 */
}

/* ========================================================================
 * 把 value 按小端写进 buf 的第 pos 个字节起，占 len 个字节。
 * ======================================================================== */
void util_put_le(uint8_t *buf, int pos, int len, uint32_t value)
{
    int i;

    for (i = 0; i < len; ++i) {

        buf[pos + i] = (uint8_t)((value >> (8 * i)) & 0xFFu);
    }
}

uint32_t util_get_le(const uint8_t *buf, int pos, int len)
{
    uint32_t value = 0u;
    int i;

    for (i = 0; i < len; ++i) {
        value |= ((uint32_t)buf[pos + i]) << (8 * i);
    }
    return value;
}

int util_is_little_endian(void)
{
    uint16_t v = 0x0001u;

    return (int)(*(const uint8_t *)&v);
}

void util_copy_str(char *dst, const char *src, int size)
{
    int i;

    if (dst == NULL || src == NULL || size <= 0) {
        return;
    }

    /*
     * 逐字符拷贝，最多拷 size-1 个。
     * 一旦遇到源的结束符 '\0'，把它也拷过去然后立刻返回。
     */
    for (i = 0; i < size - 1; ++i) {
        dst[i] = src[i];
        if (src[i] == '\0') {
            return;     /* 已经拷完了，包括结束符 */
        }
    }

    /* 走到这里说明源串太长、被截断了， */
    dst[size - 1] = '\0';
}
