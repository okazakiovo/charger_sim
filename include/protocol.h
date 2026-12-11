#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdint.h>

/* ========================================================================
 * 报文定义（简化版 GB/T 27930）
 * ======================================================================== */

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
