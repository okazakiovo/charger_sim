/* ==========================================================================
 * main.c —— 命令行入口：解析参数，分发到各子命令
 *
 * 支持的命令见 usage()。
 * ========================================================================== */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "codec.h"
#include "protocol.h"
#include "simulate.h"
#include "util.h"

/* ========================================================================
 * usage —— 打印帮助信息
 * ======================================================================== */
static void usage(void)
{
    printf("\n");
    printf("charger-sim  -  charging-pile protocol simulator / test tool\n");
    printf("\n");
    printf("usage:\n");
    printf("  charger-sim --list\n");
    printf("  charger-sim --decode <MSG> <byte> [byte] ...\n");
    printf("  charger-sim --encode <MSG> field=value [field=value] ...\n");
    printf("  charger-sim --run <scenario>\n");
    printf("  charger-sim --endian\n");
    printf("\n");
    printf("examples:\n");
    printf("  charger-sim --decode BCL A0 0F E2 04 01 05 1E 00\n");
    printf("  charger-sim --encode BCL req_volt=400 req_curr=125 mode=1\n");
    printf("  charger-sim --run normal\n");
    printf("  charger-sim --endian\n");
    printf("\n");
}

/* ========================================================================
 * cmd_list —— 打印"支持哪些报文"
 * ======================================================================== */
static void cmd_list(void)
{
    int i;

    printf("\n");
    printf("%-6s %-12s %-5s %-7s %s\n", "NAME", "ID", "DLC", "OWNER", "FIELDS");
    printf("------------------------------------------------------\n");

    /* 遍历整张表：proto_count() 告诉我有几条，proto_at(i) 取第 i 条 */
    for (i = 0; i < proto_count(); ++i) {
        const MsgDef *m = proto_at(i);
        printf("%-6s 0x%08X   %-5d %-7c %d\n",
               m->name, m->id, m->dlc, m->owner, m->field_count);
    }

    printf("\n");
    printf("OWNER: C = charger, B = BMS\n");
    printf("\n");
}

static int cmd_decode(int argc, char **argv)
{
    const MsgDef *m;        /* 查到的报文定义 */
    uint8_t buf[CAN_MAX_DLC];         /* 解析出来的 8 个字节 */
    char text[256];         /* 拼起来的大字符串 */
    int len;                /* text 当前长度 */
    int got;                /* 实际解析出几个字节 */
    int i;

    /* 至少要 4 个参数：程序名 + --decode + 报文名 + 1 个字节 */
    if (argc < 4) {
        util_err("usage: --decode <MSG> <byte> [byte] ...");
        return 1;
    }

    /* 第 1 步：argv[2] 是报文名，去表里查 */
    m = proto_by_name(argv[2]);
    if (m == NULL) {
        util_err("unknown message: %s  (try --list)", argv[2]);
        return 1;
    }

    len = 0;
    text[0] = '\0';
    for (i = 3; i < argc; ++i) {
        /*
         * snprintf(dst, size, fmt, ...) 会最多写 size-1 个字符再补 '\0'。
         * 返回值 w 是"原本想写多少字符"（不含 '\0'）。
         */
        int w = snprintf(text + len, sizeof(text) - (size_t)len, "%s ", argv[i]);

        if (w < 0) {
            break;          /* 编码错误，放弃 */
        }
        if ((size_t)w >= sizeof(text) - (size_t)len) {
            break;          /* 缓冲区快满了，后面的不要了 */
        }
        len += w;           /* 前进 w 个字符，准备接下一段 */
    }

    /* 第 3 步：把 "A0 0F E2 04 ..." 解析成字节，写进 buf。 */
    got = util_parse_hex(text, buf, (int)sizeof(buf));

    if (got < 0) {
        util_err("invalid hex string: %s", text);
        return 1;
    }
    if (got != m->dlc) {
        /* 字节数对不上。比如 BCL 要 8 个，你只给了 6 个 */
        util_err("%s expects %d bytes, got %d", m->name, m->dlc, got);
        return 1;
    }

    /* 第 4 步：打印报文名和基本信息 */
    printf("\n");
    printf("message : %s   id=0x%08X   dlc=%d   owner=%c\n",
           m->name, m->id, m->dlc, m->owner);
    printf("--------------------------------------------------\n");

    /* 第 5 步：核心 —— 让 codec.c 去解码并打印每个字段 */
    codec_dump(m, buf);

    printf("--------------------------------------------------\n");

    /* 第 6 步：交叉验证 —— 用物理常识反过来检查解码结果是否合理。 */
    {
        double v = 0.0;
        double a = 0.0;

        /* codec_get 返回 0 表示"这个字段存在且取成功"。 */
        if (codec_get(m, buf, "req_volt", &v) == 0 &&
            codec_get(m, buf, "req_curr", &a) == 0) {

            double kw = v * a / 1000.0;

            /* 480kW 是当前量产桩的功率上限，超过就很可疑 */
            printf("power   : %.1f V x %.1f A = %.1f kW  -> %s\n",
                   v, a, kw,
                   (kw > 0.0 && kw <= 480.0) ? "reasonable" : "SUSPICIOUS");
        }
    }

    printf("\n");
    return 0;
}

static int cmd_encode(int argc, char **argv)
{
    const MsgDef *m;
    uint8_t buf[CAN_MAX_DLC];
    char hex[64];
    int i;

    if (argc < 4) {
        util_err("usage: --encode <MSG> field=value ...");
        return 1;
    }

    m = proto_by_name(argv[2]);
    if (m == NULL) {
        util_err("unknown message: %s  (try --list)", argv[2]);
        return 1;
    }

    /* 从全 0 开始编码，没设置的字段就保持 0 */
    memset(buf, 0, sizeof(buf));

    /* 逐个处理 argv[3]、argv[4]... */
    for (i = 3; i < argc; ++i) {
        char name[NAME_LEN];    /* 存拆分出来的字段名 */
        const char *eq;         /* 指向 '=' 的位置 */
        int n;                  /* 字段名有多长 */
        double v;
        int rc;

        /* 找等号 */
        eq = strchr(argv[i], '=');
        if (eq == NULL) {
            util_err("bad argument '%s' (expected field=value)", argv[i]);
            return 1;
        }

        n = (int)(eq - argv[i]);

        /* 两种情况分开报错，不要合并。 */
        if (n <= 0) {
            util_err("empty field name in '%s' (should be field=value)", argv[i]);
            return 1;
        }
        if (n >= NAME_LEN) {
            util_err("field name too long (max %d chars): %s", NAME_LEN - 1, argv[i]);
            return 1;
        }

        /* 手动拷贝前面 n 个字符，再补结束符 —— 不能用 strcpy，因为没有结束符 */
        memcpy(name, argv[i], (size_t)n);
        name[n] = '\0';

        v = atof(eq + 1);

        rc = codec_set(m, buf, name, v);
        if (rc == -1) {
            util_err("%s has no field '%s'", m->name, name);
            return 1;
        }
        if (rc == -2) {
            util_err("%s.%s = %.3f is out of the field's range", m->name, name, v);
            return 1;
        }
    }

    /* 编码完成，打印结果 */
    util_hex(buf, m->dlc, hex, (int)sizeof(hex));

    printf("\n");
    printf("message : %s   id=0x%08X\n", m->name, m->id);
    printf("raw     : %s\n", hex);
    printf("--------------------------------------------------\n");
    codec_dump(m, buf);
    printf("--------------------------------------------------\n\n");

    return 0;
}

/* ========================================================================
 * cmd_endian —— 演示"字节序"这个坑
 * ======================================================================== */
static void cmd_endian(void)
{
    const uint8_t raw[2] = { 0xA0, 0x0F };   /* 故意写死的两个字节 */
    uint32_t le;
    uint32_t be;

    /* 小端：用项目里那个函数读 */
    le = util_get_le(raw, 0, 2);

    /* 大端：手工写一遍，把顺序反过来拼 */
    be = ((uint32_t)raw[0] << 8) | (uint32_t)raw[1];

    printf("\n");
    printf("host byte order : %s\n",
           util_is_little_endian() ? "little-endian" : "big-endian");
    printf("raw bytes       : A0 0F\n");
    printf("--------------------------------------------------\n");
    printf("read as little  : 0x%04X = %-6u x 0.1 = %8.1f V\n",
           (unsigned)le, (unsigned)le, (double)le * 0.1);
    printf("read as big     : 0x%04X = %-6u x 0.1 = %8.1f V\n",
           (unsigned)be, (unsigned)be, (double)be * 0.1);
    printf("--------------------------------------------------\n");
    printf("expected        : 400.0 V   (raw 4000)\n");
    printf("\n");
    printf("lesson: the same two bytes decode to 400.0 V or 4097.5 V\n");
    printf("        depending on byte order. never guess -- check the spec.\n");
    printf("\n");
}

int main(int argc, char **argv)
{
    /* 第一步：建表。整个程序只做一次 */
    proto_init();

    /* 不带任何参数 -> 打印帮助，返回 1（表示"用法错误"） */
    if (argc < 2) {
        usage();
        return 1;
    }

    /* --help / -h -> 打印帮助，返回 0（表示"正常退出"） */
    if (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0) {
        usage();
        return 0;
    }

    /* --list -> 列出所有报文 */
    if (strcmp(argv[1], "--list") == 0) {
        cmd_list();
        return 0;
    }

    /* --decode -> 解码。注意这里把 argc/argv 整个传下去，
     * 因为 cmd_decode 需要看 argv[2]（报文名）和 argv[3..]（字节） */
    if (strcmp(argv[1], "--decode") == 0) {
        return cmd_decode(argc, argv);
    }

    /* --encode -> 编码 */
    if (strcmp(argv[1], "--encode") == 0) {
        return cmd_encode(argc, argv);
    }

    /* --endian -> 字节序演示 */
    if (strcmp(argv[1], "--endian") == 0) {
        cmd_endian();
        return 0;
    }

    /* --run -> 跑场景。argv[2] 是场景名，如 normal */
    if (strcmp(argv[1], "--run") == 0) {
        if (argc < 3) {
            /* 只写了 --run 没写场景名，列出可选项让用户挑 */
            sim_list_scenarios();
            return 1;
        }
        return sim_run(argv[2]);
    }

    /* 走到这里说明参数不认识 */
    util_err("unknown option: %s", argv[1]);
    usage();
    return 1;
}
