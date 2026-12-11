/* ==========================================================================
 * main.c  ——  "前台的接待员"：解析命令行，把活派给对应的函数
 * ==========================================================================
 *
 * 【这个文件在整个项目里的位置】
 *
 *   它是程序的入口。用户敲下：
 *       charger-sim --decode BCL A0 0F E2 04 01 05 1E 00
 *   这个字符串是怎么变成一次解码操作的？就是本文件在干的事。
 *
 * 【本文件的技术含量其实是全项目最低的】
 *
 *   90% 的代码是"比较字符串 -> 调用对应函数"，没有任何算法。
 *   真正的逻辑都在 codec.c 和 simulate.c 里。
 *
 *   所以读本项目时，main.c 应该放在后面读，而且只读
 *   main() 和 cmd_decode() 两个函数就够了，其余三个可以跳过。
 *
 * 【但它教了一个很重要的东西：argc / argv】
 *   这是 C 程序接收命令行参数的唯一方式，所有命令行工具都用它。
 * ========================================================================== */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "codec.h"
#include "protocol.h"
#include "simulate.h"
#include "util.h"

/* ==========================================================================
 * usage —— 打印帮助信息
 * ==========================================================================
 * 没什么技术含量，就是一堆 printf。
 * 唯一的讲究：当用户不带参数、或者敲错参数时，打印它，然后返回非 0 退出码。
 */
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

/* ==========================================================================
 * cmd_list —— 打印"支持哪些报文"
 * ==========================================================================
 * 就是遍历报文表，一行一条打印出来。
 *
 * 【格式串里的数字是怎么定的？】
 *   %-6s  名字左对齐占 6 位（"CHM" 后面补 3 个空格）
 *   %-12s ID 占 12 位（"0x1801F100" 正好 10 个字符，再补 2 个）
 *   这样所有列能对齐，像一张表格。
 */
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

/* ==========================================================================
 * cmd_decode —— 实现 --decode 命令（★ 本文件唯一值得读的函数）
 * ==========================================================================
 *
 * 用户输入：
 *     charger-sim --decode BCL A0 0F E2 04 01 05 1E 00
 *
 * 【C 基础】argc 和 argv 到底是什么？
 *
 *   当你运行一个 C 程序时，操作系统把命令行"拆成单词"交给你：
 *
 *     argc = 11            （参数个数，argument count）
 *     argv[0] = "charger-sim"      ← 程序自己的名字
 *     argv[1] = "--decode"         ← 第一个参数
 *     argv[2] = "BCL"
 *     argv[3] = "A0"               ← 注意：每个字节是"一个独立的字符串"
 *     argv[4] = "0F"
 *     argv[5] = "E2"
 *     ...
 *     argv[10] = "00"
 *     argv[11] = NULL              ← 数组末尾一定是 NULL，方便遍历
 *
 *   argv 的类型是 char **，意思是"指向字符指针的指针"，
 *   说白了就是"一个字符串数组"。
 *
 *   【为什么要拼成一个字符串？】
 *   因为 util_parse_hex 接受的是一个"整串"，所以先用循环把
 *   argv[3] 到 argv[10] 用空格连起来，变成
 *   "A0 0F E2 04 01 05 1E 00 "，再交给解析函数。
 * ========================================================================== */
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

    /*
     * 第 2 步：把 argv[3] 开始的每个字符串，用空格连成一个大字符串。
     *
     * 【为什么循环体里要写这么啰嗦？】
     *   这是在"往缓冲区里追加"，必须时刻知道还剩多少空间，
     *   否则就会写越界。这段是本文件最典型的"防御式写法"：
     *       - snprintf 最多只写剩余空间那么多
     *       - 检查返回值 w 是否超出
     *       - 超了就 break，宁可截断也不越界
     */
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

    /*
     * 第 3 步：把 "A0 0F E2 04 ..." 解析成字节，写进 buf。
     *
     * 第三个参数 sizeof(buf) 是【容量上限】，不是"要解析几个"：
     *   最多只能写 8 个，超了就返回 -1，绝不越界。
     *
     * 实际写几个，由输入决定：
     *   输入 8 组 -> 写 8 个，got = 8
     *   输入 3 组 -> 写 3 个，got = 3
     * 对不对外面再查（got 要和 m->dlc 相等）。
     */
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

    /*
     * 第 6 步：交叉验证 —— 用物理常识反过来检查解码结果是否合理。
     *
     * 这是"测试思维"的体现：不能只信工具显示的数。
     * 如果字节序搞错了，会解出 4097V × 12816A 这种荒谬值，
     * 这里就会打印 SUSPICIOUS，一眼就能看出问题。
     *
     * 【这段为什么用大括号包起来？】
     *   这是 C 里的"作用域块"。变量 v、a、kw 只在这个块内有效，
     *   出了块就释放，不会污染函数其他部分。
     *   好处是可以就近声明变量，用完即弃。
     */
    {
        double v = 0.0;
        double a = 0.0;

        /*
         * codec_get 返回 0 表示"这个字段存在且取成功"。
         * 只有报文里同时有 req_volt 和 req_curr（也就是 BCL）才会进这个分支。
         * 用 && 连接，前一个失败就不会算后一个（短路求值）。
         */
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

/* ==========================================================================
 * cmd_encode —— 实现 --encode 命令（--decode 的反向）
 * ==========================================================================
 *
 * 用户输入：
 *     charger-sim --encode BCL req_volt=400 req_curr=125 mode=1
 *
 * 每个参数都是 "字段名=数值" 的形式，这里要把它拆开。
 *
 * 【C 基础】strchr 是什么？
 *   在字符串里找一个字符，返回它第一次出现的位置（指针）。
 *   找不到就返回 NULL。
 *   这里用它找 '='，把 "req_volt=400" 劈成两半。
 * ========================================================================== */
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

        /*
         * 【C 基础】`eq - argv[i]` 是什么？
         *   两个指针相减 = 它们之间隔了多少个元素。
         *   "req_volt=400" 里 '=' 在第 8 个位置，所以 eq - argv[i] == 8。
         *   这正是字段名的长度。
         */
        n = (int)(eq - argv[i]);

        /*
         * 两种情况分开报错，不要合并。
         *   n <= 0  ：等号在最前面，字段名是空的，比如 "=400"
         *   n >= 24 ：字段名太长，超过 name[NAME_LEN] 的容量
         * 合并成一句 "too long" 会把"空字段名"也说成"太长"，误导人。
         */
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

        /*
         * 等号后面那截是数值字符串，用 atof 转成 double。
         * 【C 基础】atof = ASCII to float，把 "400.5" 转成 400.5。
         *   它不会报错：传 "abc" 会返回 0.0。真实项目里应该用 strtod 并检查。
         */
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

/* ==========================================================================
 * cmd_endian —— 演示"字节序"这个坑
 * ==========================================================================
 *
 * 纯粹是教学用的。同一组字节 A0 0F：
 *   按小端读 -> 4000  -> 400.0V   （正确）
 *   按大端读 -> 40975 -> 4097.5V  （荒谬，一眼看出错了）
 *
 * 这个命令存在的意义：让你亲眼看到"字节序搞错会有多离谱"。
 * ========================================================================== */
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

/* ==========================================================================
 * main —— 程序入口
 * ==========================================================================
 *
 * 【执行顺序】
 *   1. 先把报文表建好（proto_init）
 *   2. 看用户给了什么参数
 *   3. 用 strcmp 比较，分派到对应的处理函数
 *   4. 返回对应的退出码
 *
 * 【为什么必须先调 proto_init()？】
 *   因为后面所有操作（查报文、编解码）都依赖那张表。
 *   如果不先建表，proto_by_name 会返回 NULL，程序到处报"找不到报文"。
 *
 * 【if 链 vs switch】
 *   C 的 switch 只能比较整数，不能比较字符串（字符串是数组）。
 *   所以只能写一长串 if + strcmp。
 *   这是 C 语言写命令行工具的标准形态，看到不要觉得土。
 * ========================================================================== */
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
