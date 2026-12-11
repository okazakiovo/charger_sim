/* ==========================================================================
 * protocol.c —— 报文定义表
 *
 * proto_init() 用一张表描述 9 种报文的 ID、长度、发送方与字段布局。
 * 新增报文只需在表中追加，其余代码无需修改。
 * ========================================================================== */

#include "protocol.h"
#include "util.h"

#include <string.h>

/* 报文数组：12 个"格子"，每个格子能装下一条报文的全部信息 */
static MsgDef g_msgs[MAX_MSGS];

static int g_count = 0;

static MsgDef *new_msg(const char *name, unsigned int id, int dlc, char owner)
{
    MsgDef *m;

    /* 安全检查：格子用完了就返回 NULL，让调用方去处理。 */
    if (g_count >= MAX_MSGS) {
        return NULL;
    }

    /* 取出下一个空格子的地址，然后把已用计数 +1 */
    m = &g_msgs[g_count];
    g_count++;

    memset(m, 0, sizeof(*m));

    /* 填入三个基本属性。 */
    util_copy_str(m->name, name, NAME_LEN);
    m->id    = id;
    m->dlc   = dlc;
    m->owner = owner;

    /* 注意：这里没有给 field_count 赋值。 */
    return m;
}

/* ========================================================================
 * 给某条报文添加一个字段。
 * ======================================================================== */
static void add_field(MsgDef *m, const char *name,
                      int start, int len,
                      double res, double offset,
                      const char *unit)
{
    FieldDef *f;

    /* 两个安全检查，缺一不可： */
    if (m == NULL || m->field_count >= MAX_FIELDS) {
        return;
    }

    /* 取出下一个空字段的位置，并把字段计数 +1 */
    f = &m->fields[m->field_count];
    m->field_count++;

    /* 同样先清零，再逐项填值 */
    memset(f, 0, sizeof(*f));
    util_copy_str(f->name, name, NAME_LEN);
    util_copy_str(f->unit, unit, UNIT_LEN);

    f->start  = start;
    f->len    = len;
    f->res    = res;
    f->offset = offset;
}

/* ========================================================================
 * 三、填表：把 9 种报文一条条建出来
 * ======================================================================== */
void proto_init(void)
{
    MsgDef *m;

    /* 重置已用计数。这样即使本函数被调用多次，也是从头开始填，不会累加 */
    g_count = 0;

    /* ① 握手阶段 */
    m = new_msg("CHM", 0x1801F100u, CAN_MAX_DLC, 'C');   /* C = charger，充电机发的 */
    add_field(m, "ver",      0, 1, 1.0, 0.0, "");       /* 协议版本，1 字节 */

    m = new_msg("BHM", 0x1801F200u, CAN_MAX_DLC, 'B');   /* B = BMS，电池发的 */
    add_field(m, "ver",      0, 1, 1.0, 0.0, "");       /* 协议版本，1 字节 */
    add_field(m, "max_volt", 1, 2, 0.1, 0.0, "V");      /* 最高允许电压，×10 存放 */

    /* ② 辨识阶段 */
    m = new_msg("CRM", 0x1802F100u, CAN_MAX_DLC, 'C');
    add_field(m, "result",   0, 1, 1.0, 0.0, "");       /* 辨识结果，0xAA 表示成功 */

    m = new_msg("BRM", 0x1802F200u, CAN_MAX_DLC, 'B');
    add_field(m, "batt_type", 0, 1, 1.0, 0.0, "");      /* 电池类型编号 */
    add_field(m, "capacity",  1, 2, 0.1, 0.0, "Ah");    /* 额定容量，×10 存放 */

    /* ③ 参数配置阶段 */
    m = new_msg("BCP", 0x1803F200u, CAN_MAX_DLC, 'B');
    add_field(m, "max_volt", 0, 2, 0.1, 0.0, "V");      /* 电池允许的最高电压 */
    add_field(m, "max_curr", 2, 2, 0.1, 0.0, "A");      /* 电池允许的最大电流 */
    add_field(m, "soc",      4, 1, 0.4, 0.0, "%");      /* 电量百分比，分辨率 0.4 */

    m = new_msg("CML", 0x1803F100u, CAN_MAX_DLC, 'C');
    add_field(m, "max_volt", 0, 2, 0.1, 0.0, "V");      /* 桩能输出的最高电压 */
    add_field(m, "max_curr", 2, 2, 0.1, 0.0, "A");      /* 桩能输出的最大电流 */

    /* ④ 充电阶段 —— 整个协议最核心的两条报文 */
    m = new_msg("BCL", 0x1804F200u, CAN_MAX_DLC, 'B');
    add_field(m, "req_volt",  0, 2, 0.1, 0.0, "V");     /* 需求电压 ★ 最重要 */
    add_field(m, "req_curr",  2, 2, 0.1, 0.0, "A");     /* 需求电流 ★ 最重要 */
    add_field(m, "mode",      4, 1, 1.0, 0.0, "");      /* 充电模式：1 = 恒流 */
    add_field(m, "status",    5, 1, 1.0, 0.0, "");      /* 状态位，见下方说明 */
    add_field(m, "total_min", 6, 2, 1.0, 0.0, "min");   /* 本次已充时长（分钟） */

    /* 【关于 status 这个字节】 */

    m = new_msg("CCS", 0x1804F100u, CAN_MAX_DLC, 'C');
    add_field(m, "out_volt", 0, 2, 0.1, 0.0, "V");      /* 桩实际输出的电压 */
    add_field(m, "out_curr", 2, 2, 0.1, 0.0, "A");      /* 桩实际输出的电流 */

    /* ⑤ 结束阶段 */
    m = new_msg("CST", 0x1805F100u, CAN_MAX_DLC, 'C');
    add_field(m, "reason",   0, 1, 1.0, 0.0, "");       /* 中止原因代码 */

    /* 到这里 9 条报文全部填完： */
}

int proto_count(void)
{
    return g_count;
}

const MsgDef *proto_at(int index)
{
    if (index < 0 || index >= g_count) {
        return NULL;
    }
    return &g_msgs[index];
}

const MsgDef *proto_by_name(const char *name)
{
    int i;

    /* 先挡住空指针，避免 strcmp 传 NULL 直接崩 */
    if (name == NULL) {
        return NULL;
    }

    for (i = 0; i < g_count; ++i) {
        if (strcmp(g_msgs[i].name, name) == 0) {
            return &g_msgs[i];
        }
    }

    return NULL;    /* 走到这里说明没找到 */
}

/* ========================================================================
 * 按 CAN ID 查找报文。
 * ======================================================================== */
const MsgDef *proto_by_id(unsigned int id)
{
    int i;

    for (i = 0; i < g_count; ++i) {
        if (g_msgs[i].id == id) {
            return &g_msgs[i];
        }
    }
    return NULL;
}

int proto_field_index(const MsgDef *m, const char *field)
{
    int i;

    if (m == NULL || field == NULL) {
        return -1;
    }

    for (i = 0; i < m->field_count; ++i) {
        if (strcmp(m->fields[i].name, field) == 0) {
            return i;
        }
    }
    return -1;
}
