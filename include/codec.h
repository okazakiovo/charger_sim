#ifndef CODEC_H
#define CODEC_H

#include <stdint.h>
#include "protocol.h"

/*
 * 编解码：物理值 <-> 8 字节原始数据
 *
 *   codec_set(m, buf, "req_volt", 400.0)  -> 往 buf 里写 4000（小端）
 *   codec_get(m, buf, "req_volt", &val)   -> 从 buf 读出 400.0
 *
 * 返回值：
 *    0  成功
 *   -1  字段不存在
 *   -2  数值超出该字段能表示的范围
 */

int  codec_set(const MsgDef *m, uint8_t *buf, const char *field, double value);
int  codec_get(const MsgDef *m, const uint8_t *buf, const char *field, double *value);

/* 把 buf 清零（模拟一次全新的报文） */
void codec_zero(const MsgDef *m, uint8_t *buf);

/* 把 buf 里所有字段解码并打印出来（调试用，也是这个工具的主要输出） */
void codec_dump(const MsgDef *m, const uint8_t *buf);

#endif /* CODEC_H */
