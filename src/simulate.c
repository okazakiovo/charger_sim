/* ==========================================================================
 * simulate.c —— 场景模拟与断言
 *
 * 按时间轴发出报文，在关键点校验结果，最后汇总 PASS / FAIL。
 * ========================================================================== */

#include "simulate.h"
#include "codec.h"
#include "protocol.h"
#include "util.h"

#include <stdio.h>
#include <string.h>

typedef struct {
    int    now_ms;          /* 虚拟时钟（毫秒）。模拟"现在几点" */
    int    frames;          /* 已经"发送"了多少帧报文 */
    int    errors;          /* 失败的检查点个数。最后靠它判断 PASS / FAIL */
    uint8_t last[CAN_MAX_DLC];        /* 缓存最近发出的一帧原始数据，供断言回头查验 */
    const MsgDef *last_msg; /* 最近一帧对应哪条报文定义 */
} Sim;

/* ==========================================================================
 * 二、小工具
 * ========================================================================== */

/*
 * 时钟往前走 ms 毫秒。
 * 就这么一行，但它是"虚拟时钟"的全部实现 —— 没有 sleep，不占真实时间。
 */
static void sim_tick(Sim *s, int ms)
{
    s->now_ms += ms;
}

static int set_one(Sim *s, const MsgDef *m, uint8_t *buf,
                   const char *fname, double v)
{
    int rc;

    if (fname == NULL) {
        return 0;
    }

    rc = codec_set(m, buf, fname, v);

    if (rc == -1) {
        /* 报文里没有这个字段名 —— 多半是调用方写错了 */
        util_err("%s has no field '%s'", m->name, fname);
        s->errors++;
        return -1;
    }
    if (rc == -2) {
        /* 数值超过这个字段能表示的物理范围（比如 1 字节字段塞了 300） */
        util_err("%s.%s = %.3f is out of the field's range", m->name, fname, v);
        s->errors++;
        return -1;
    }
    return 0;
}

static void send_msg(Sim *s, const char *name,
                     const char *f1, double v1,
                     const char *f2, double v2,
                     const char *f3, double v3)
{
    const MsgDef *m;                /* 查到的报文定义（说明书） */
    uint8_t buf[CAN_MAX_DLC];       /* 这一帧的 8 个字节（先在栈上造好） */
    char hex[64];                   /* 用于打印的可读字符串，如 "A0 0F ..." */

    /* 第 1 步：按名字查报文定义 */
    m = proto_by_name(name);
    if (m == NULL) {
        util_err("unknown message '%s'", name);
        s->errors++;        /* 记一笔错，最后会判 FAIL */
        return;             /* 直接退出，这一帧不发了 */
    }

    /* 第 2 步：把 8 个格子清零 */
    memset(buf, 0, sizeof(buf));

    /* 第 3 步：把三组"字段名 + 值"编码进 buf */
    set_one(s, m, buf, f1, v1);
    set_one(s, m, buf, f2, v2);
    set_one(s, m, buf, f3, v3);

    /* 第 4 步：缓存这一帧 */
    memcpy(s->last, buf, sizeof(buf));
    s->last_msg = m;

    /* 第 5 步：帧数 +1 */
    s->frames++;

    /* 第 6 步：把字节转成可读字符串 */
    util_hex(buf, m->dlc, hex, (int)sizeof(hex));

    /* 第 7 步：打印这一行 */
    printf("[%3d.%03ds] %c -> %c   %-3s  %s\n",
           s->now_ms / 1000,                    /* 秒：整数除法去掉毫秒 */
           s->now_ms % 1000,                    /* 毫秒：取余数 */
           m->owner,                            /* 谁发的 */
           (m->owner == 'C') ? 'B' : 'C',       /* 发给谁：反过来 */
           m->name,                             /* 报文名 */
           hex);                                /* 8 个字节的文本形式 */
}

/* ========================================================================
 * 三、断言：测试工具的灵魂
 * ======================================================================== */

static int expect_near(Sim *s, const char *label, double actual, double expected)
{
    double d = actual - expected;

    /* 取绝对值：C 标准库有 fabs，但这里手写一行更直观 */
    if (d < 0.0) {
        d = -d;
    }

    if (d > 0.05) {
        printf("  [FAIL] %-22s expect %.3f, got %.3f\n", label, expected, actual);
        s->errors++;
        return 0;
    }

    printf("  [ OK ] %-22s %.3f\n", label, actual);
    return 1;
}

/*
 * 断言：某个条件为真。
 * 用于"相等"以外的判断，比如"是否超限""是否超时"。
 */
static int expect_true(Sim *s, const char *label, int cond)
{
    if (cond) {
        printf("  [ OK ] %s\n", label);
        return 1;
    }

    printf("  [FAIL] %s\n", label);
    s->errors++;        /* ← 这一行决定了整个场景最终是 PASS 还是 FAIL */
    return 0;
}

static int print_result(const Sim *s)
{
    /*
     * 英文单复数：1 frame / 2 frames，1 error / 2 errors。
     * 这是输出给人看的，写成 "1 frames" 会显得不细致。
     */
    const char *fs = (s->frames == 1) ? "frame" : "frames";
    const char *es = (s->errors == 1) ? "error" : "errors";

    printf("\n");

    if (s->errors == 0) {
        printf("RESULT: PASS   (%d %s, 0 %s)\n", s->frames, fs, es);
        return 0;
    }

    printf("RESULT: FAIL   (%d %s, %d %s)\n", s->frames, fs, s->errors, es);
    return 1;
}

/* ========================================================================
 * 四、场景 1：normal —— 完整充电流程
 * ======================================================================== */
static int run_normal(void)
{
    Sim s;
    uint8_t bcl[CAN_MAX_DLC];         /* 备份 BCL 那一帧的原始字节 */
    uint8_t ccs[CAN_MAX_DLC];         /* 备份 CCS 那一帧的原始字节 */
    double volt = 0.0;
    double curr = 0.0;
    double out_volt = 0.0;
    double out_curr = 0.0;
    int diff_v;
    int diff_a;

    memset(&s, 0, sizeof(s));

    printf("== scenario: normal  (full charging flow) ==\n\n");

    /* ------------------------------------------------------------------
     * ① 握手阶段
     * ------------------------------------------------------------------ */
    /* 充电机在 t=0 发出 CHM，说"我支持协议版本 1" */
    send_msg(&s, "CHM", "ver", 1.0, NULL, 0.0, NULL, 0.0);

    sim_tick(&s, 250);      /* 过 250ms */

    /* BMS 回 BHM，说"我也支持版本 1，电池最高承受 750V" */
    send_msg(&s, "BHM", "ver", 1.0, "max_volt", 750.0, NULL, 0.0);

    sim_tick(&s, 250);

    /* ------------------------------------------------------------------
     * ② 辨识阶段
     * ------------------------------------------------------------------ */
    /* 充电机确认"我认出你了"，170 = 0xAA 是协议约定的成功标志 */
    send_msg(&s, "CRM", "result", 170.0, NULL, 0.0, NULL, 0.0);

    sim_tick(&s, 250);

    /* BMS 报告自己是磷酸铁锂（类型 1），容量 100Ah */
    send_msg(&s, "BRM", "batt_type", 1.0, "capacity", 100.0, NULL, 0.0);

    sim_tick(&s, 250);

    /* ------------------------------------------------------------------
     * ③ 参数配置阶段
     * ------------------------------------------------------------------ */
    /* BMS 说"我最多接受 750V / 200A，当前电量 50%" */
    send_msg(&s, "BCP", "max_volt", 750.0, "max_curr", 200.0, "soc", 50.0);

    sim_tick(&s, 250);

    /* 充电机说"我最多能输出 750V / 250A" */
    send_msg(&s, "CML", "max_volt", 750.0, "max_curr", 250.0, NULL, 0.0);

    sim_tick(&s, 250);

    /* ------------------------------------------------------------------
     * ④ 充电阶段 —— 全流程最关键的两帧
     * ------------------------------------------------------------------ */
    /* BMS 提需求：要 400V / 125A，恒流模式 */
    send_msg(&s, "BCL", "req_volt", 400.0, "req_curr", 125.0, "mode", 1.0);

    /* ★ 把这一帧的原始字节单独存起来，后面断言要用 */
    memcpy(bcl, s.last, sizeof(bcl));

    sim_tick(&s, 50);       /* 充电阶段报文周期更短：50ms */

    /* 充电机回应：正在输出 400V / 125A */
    send_msg(&s, "CCS", "out_volt", 400.0, "out_curr", 125.0, NULL, 0.0);

    memcpy(ccs, s.last, sizeof(ccs));

    sim_tick(&s, 50);

    /* ------------------------------------------------------------------
     * ⑤ 结束阶段
     * ------------------------------------------------------------------ */
    /* 充电机发 CST 说明中止原因，reason=1 表示正常结束 */
    send_msg(&s, "CST", "reason", 1.0, NULL, 0.0, NULL, 0.0);

    /* ==================================================================
     * 检查点：这才是"测试"的部分
     * ================================================================== */
    printf("\n-- checkpoints --\n");

    /* 第 1、2 条：把 BCL 的字节解回来，看是不是当初编进去的 400V / 125A。 */
    codec_get(proto_by_name("BCL"), bcl, "req_volt", &volt);
    codec_get(proto_by_name("BCL"), bcl, "req_curr", &curr);
    expect_near(&s, "BCL.req_volt", volt, 400.0);
    expect_near(&s, "BCL.req_curr", curr, 125.0);

    /* 第 3、4 条：同样验证 CCS 那一帧 */
    codec_get(proto_by_name("CCS"), ccs, "out_volt", &out_volt);
    codec_get(proto_by_name("CCS"), ccs, "out_curr", &out_curr);
    expect_near(&s, "CCS.out_volt", out_volt, 400.0);
    expect_near(&s, "CCS.out_curr", out_curr, 125.0);

    /* 第 5、6 条：★ 整个测试的灵魂 ★ */
    diff_v = (int)((out_volt - volt) * 1000.0);
    diff_a = (int)((out_curr - curr) * 1000.0);
    if (diff_v < 0) diff_v = -diff_v;
    if (diff_a < 0) diff_a = -diff_a;

    expect_true(&s, "CCS follows BCL (voltage)", diff_v <= 50);
    expect_true(&s, "CCS follows BCL (current)", diff_a <= 50);

    /* 顺带打印功率，作为一种"物理常识校验"。 */
    printf("  [INFO] power = %.1f kW\n", volt * curr / 1000.0);

    return print_result(&s);
}

static int run_timeout(void)
{
    Sim s;

    memset(&s, 0, sizeof(s));

    printf("== scenario: timeout  (BMS never answers BHM) ==\n\n");

    /* 正常发出 CHM */
    send_msg(&s, "CHM", "ver", 1.0, NULL, 0.0, NULL, 0.0);

    /* 这里本该收到 BHM，但我们故意让它永远不到。 */
    sim_tick(&s, HANDSHAKE_TIMEOUT_MS);

    /* 打印一笔"桩侧的判断"，- 表示没有任何报文回来 */
    printf("[%3d.%03ds] C -> -   (no BHM within %d ms, charger aborts)\n",
           s.now_ms / 1000, s.now_ms % 1000, HANDSHAKE_TIMEOUT_MS);

    printf("\n-- checkpoints --\n");

    /* 第 1 条：确认时钟真的走到了超时点。 */
    expect_true(&s, "handshake timeout reached", s.now_ms >= HANDSHAKE_TIMEOUT_MS);
    expect_true(&s, "charging never started", s.frames == 1);

    return print_result(&s);
}

/* ========================================================================
 * 六、场景 3：overshoot —— 上报电压超过协议上限
 * ======================================================================== */
static int run_overshoot(void)
{
    Sim s;
    double reported = 0.0;

    memset(&s, 0, sizeof(s));

    printf("== scenario: overshoot  (BHM reports 1200 V > 1000 V limit) ==\n\n");

    send_msg(&s, "CHM", "ver", 1.0, NULL, 0.0, NULL, 0.0);

    sim_tick(&s, 250);

    /*
     * BMS 谎报自己能承受 1200V —— 超过协议上限 1000V。
     * 这里能成功编码，因为 1200/0.1 = 12000，2 字节装得下（上限 65535）。
     */
    send_msg(&s, "BHM", "ver", 1.0, "max_volt", 1200.0, NULL, 0.0);

    /* 再解回来验证一下：确实写进去的是 1200.0 */
    codec_get(proto_by_name("BHM"), s.last, "max_volt", &reported);

    printf("\n-- checkpoints --\n");

    /* 第 1 条：确认编码没丢精度 */
    expect_near(&s, "BHM.max_volt", reported, 1200.0);

    /* 第 2 条：确认这个值确实越界了。 */
    expect_true(&s, "value exceeds protocol limit", reported > MAX_ALLOW_VOLT);

    printf("  [INFO] charger should reject: %.1f V > %.1f V\n",
           reported, MAX_ALLOW_VOLT);

    return print_result(&s);
}

/* ========================================================================
 * 七、场景分发
 * ======================================================================== */
int sim_run(const char *scenario)
{
    if (scenario == NULL) {
        return 2;
    }
    if (strcmp(scenario, "normal") == 0) {
        return run_normal();
    }
    if (strcmp(scenario, "timeout") == 0) {
        return run_timeout();
    }
    if (strcmp(scenario, "overshoot") == 0) {
        return run_overshoot();
    }

    util_err("unknown scenario: %s", scenario);
    sim_list_scenarios();
    return 2;
}

/* 当用户敲错场景名时，友好地列出所有可选项 */
void sim_list_scenarios(void)
{
    printf("available scenarios:\n");
    printf("  normal      full charging flow, all checkpoints should pass\n");
    printf("  timeout     BMS never answers BHM, charger must abort\n");
    printf("  overshoot   BHM reports voltage above the protocol limit\n");
}
