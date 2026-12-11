#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdint.h>

/*
 * ==========================================================================
 * 【术语约定】—— 看不懂注释时先回来对一下
 * ==========================================================================
 *
 *   位（bit）    ：一个 0 或 1。计算机里最小的单位。
 *
 *   字节（byte）：8 个二进制位 = 一个 0~255 的数。
 *                 报文里说的"第 0 个字节"，指的就是"第 1 格、值是 0~255 的那个数"。
 *                 写法有四种，都是同一个数：
 *                     160        十进制
 *                     0xA0       十六进制
 *                     1010 0000  二进制
 *                     （内存里只有这一种：二进制）
 *
 *   格          ：本文件注释里的口语说法，等于"一个字节"。
 *                 "8 格" = "8 个字节" = 报文数据区的全部。
 *
 *   字段（field）：报文里连续的一格或两格，比如 req_volt 占第 0、1 两格。
 *                 一个字段 = 一个物理量（电压、电流、模式……）。
 *
 *   帧（frame）  ：一条完整的报文 = 8 格 + 报文 ID + 长度等信息。
 *                 平时说的"8 个字节"，只指中间那 8 格数据。
 *
 *   报文名（如 "BCL"）：人起的标签，总线上没有这个东西。
 *                       总线上只有 ID，靠查表把 ID 翻译成名字。
 * ==========================================================================
 */

/*
 * 报文定义（简化版 GB/T 27930）
 *
 * 一个"报文"由若干"字段"组成，每个字段用下面这些信息描述：
 *   - 从第几个字节开始（start）
 *   - 占几个字节（len：1 / 2 / 4）
 *   - 分辨率（res）：存进去的整数是物理值的多少倍
 *         例：res = 0.1，存 4000 表示 400.0 V
 *   - 偏移量（offset）：真实值 = 原始值 * res + offset
 *         例：offset = -400，原始值 0 表示 -400 A
 *   - 单位（unit）
 *
 * 这就是 DBC 文件的核心思想。真实项目里这些定义放在 .dbc 文件里，
 * 这里为了简单，直接写死在代码里（用一张表描述）。
 */

#define NAME_LEN   24
#define UNIT_LEN    8
#define MAX_FIELDS  6
#define MAX_MSGS   12

/* CAN 一帧数据场最多 8 个字节 —— 这是 CAN 协议的上限，不是我们可以随便改的 */
#define CAN_MAX_DLC  8

typedef struct {
    char   name[NAME_LEN];   /* 字段名，如 "req_volt" */
    int    start;            /* 起始字节，从 0 开始 */
    int    len;              /* 占几个字节 */
    double res;              /* 分辨率 */
    double offset;           /* 偏移量 */
    char   unit[UNIT_LEN];   /* 单位，如 "V" */
} FieldDef;

typedef struct {
    unsigned int id;         /* CAN 报文 ID */
    char    name[NAME_LEN];  /* 报文名，如 "BCL" */
    int     dlc;             /* 数据长度，CAN 固定 8 */
    char    owner;           /* 谁发的：'C' 充电机，'B' BMS */
    int     field_count;     /* 有几个字段 */
    FieldDef fields[MAX_FIELDS];
} MsgDef;

/* 协议常量：面试常问的"超时时间"在这里 */
#define HANDSHAKE_TIMEOUT_MS   5000    /* 握手超时 5 秒 */
#define MAX_ALLOW_VOLT         1000.0  /* 允许的最大电压 */
#define MAX_ALLOW_CURR          500.0  /* 允许的最大电流 */

/* 初始化报文表（程序启动时调一次） */
void proto_init(void);

/* 报文表查询 */
int              proto_count(void);
const MsgDef    *proto_at(int index);
const MsgDef    *proto_by_name(const char *name);
const MsgDef    *proto_by_id(unsigned int id);

/* 在报文里找字段，返回下标；找不到返回 -1 */
int              proto_field_index(const MsgDef *m, const char *field);

#endif /* PROTOCOL_H */
