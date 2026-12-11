#ifndef UTIL_H
#define UTIL_H

#include <stdint.h>

/*
 * 通用小工具：
 *   - 日志打印
 *   - 十六进制 <-> 字节数组
 *   - 小端读写（协议解析的核心）
 */

/* 打印一行普通日志（自动换行） */
void util_log(const char *fmt, ...);

/* 打印一行错误日志到 stderr（自动加 [ERROR] 前缀） */
void util_err(const char *fmt, ...);

/*
 * 把字节数组转成 "A0 0F E2 04" 这样的字符串。
 * out_size 是 out 缓冲区总大小，函数内部会保证不越界。
 */
void util_hex(const uint8_t *buf, int len, char *out, int out_size);

/*
 * 把 "A0 0F E2 04" 或 "A00FE204" 解析成字节数组。
 * 返回解析出的字节数；格式错误返回 -1。
 * 这是缓冲区边界处理的典型案例：一定要传 max_len。
 */
int util_parse_hex(const char *text, uint8_t *out, int max_len);

/* 判断当前主机是不是小端（x86 / ARM 默认都是） */
int util_is_little_endian(void);

/*
 * 按“小端”把 value 写进 buf 的 pos 位置，占 len 个字节。
 * 小端 = 低字节放低地址。比如 0x1D4C 写 2 字节 -> 4C 1D
 *
 * 注意：这里不依赖主机字节序，完全是手工移位，
 * 所以同一份代码在大小端机器上行为一致。这是嵌入式里的标准做法。
 */
void util_put_le(uint8_t *buf, int pos, int len, uint32_t value);

/* 按“小端”从 buf 的 pos 位置读 len 个字节，拼成一个整数 */
uint32_t util_get_le(const uint8_t *buf, int pos, int len);

/* 安全的字符串拷贝：保证 dst 以 '\0' 结尾，不会越界 */
void util_copy_str(char *dst, const char *src, int size);

#endif /* UTIL_H */
