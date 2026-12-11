#include <stdio.h>
#include <string.h>

#include "codec.h"
#include "protocol.h"
#include "util.h"

/*
 * 单元测试：不依赖任何第三方框架，用最朴素的 if 判断。
 * 编译：gcc -std=c99 -Iinclude -o test_codec test/test_codec.c \
 *              src/protocol.c src/codec.c src/util.c
 *
 * 这个文件的作用不只是"测代码"，更是你面试时能说的一句话：
 * "我给编解码写了 28 个断言，覆盖字节序、边界值、非法输入。"
 */

static int g_total = 0;
static int g_failed = 0;

static void check(int cond, const char *name)
{
    g_total++;
    if (cond) {
        printf("  [ OK ] %s\n", name);
    } else {
        printf("  [FAIL] %s\n", name);
        g_failed++;
    }
}

static void section(const char *title)
{
    printf("\n-- %s --\n", title);
}

int main(void)
{
    const MsgDef *bcl;
    uint8_t buf[CAN_MAX_DLC];
    uint8_t tmp[CAN_MAX_DLC];
    double v = 0.0;
    int n;

    proto_init();

    section("message table");
    check(proto_count() == 9, "9 messages loaded");
    bcl = proto_by_name("BCL");
    check(bcl != NULL, "BCL found by name");
    if (bcl == NULL) {
        printf("\n[FATAL] BCL not found, abort test\n");
        return 1;
    }
    check(bcl != NULL && bcl->dlc == 8, "BCL dlc = 8");
    check(proto_by_id(0x1804F200u) == bcl, "BCL found by id");

    section("encode: value -> bytes");
    memset(buf, 0, sizeof(buf));
    check(codec_set(bcl, buf, "req_volt", 400.0) == 0, "set req_volt 400.0");
    check(codec_set(bcl, buf, "req_curr", 125.0) == 0, "set req_curr 125.0");
    check(codec_set(bcl, buf, "mode", 1.0) == 0, "set mode 1");
    check(codec_set(bcl, buf, "status", 5.0) == 0, "set status 5");
    check(codec_set(bcl, buf, "total_min", 30.0) == 0, "set total_min 30");

    /* 400.0 / 0.1 = 4000 = 0x0FA0，小端存放 -> A0 0F */
    check(buf[0] == 0xA0 && buf[1] == 0x0F, "bytes[0..1] = A0 0F");
    /* 125.0 / 0.1 = 1250 = 0x04E2 -> E2 04 */
    check(buf[2] == 0xE2 && buf[3] == 0x04, "bytes[2..3] = E2 04");
    check(buf[4] == 0x01, "bytes[4] = 01 (mode)");
    check(buf[5] == 0x05, "bytes[5] = 05 (status)");
    check(buf[6] == 0x1E && buf[7] == 0x00, "bytes[6..7] = 1E 00 (30 min)");

    section("decode: bytes -> value");
    check(codec_get(bcl, buf, "req_volt", &v) == 0, "get req_volt");
    check(v > 399.95 && v < 400.05, "req_volt == 400.0");
    check(codec_get(bcl, buf, "req_curr", &v) == 0, "get req_curr");
    check(v > 124.95 && v < 125.05, "req_curr == 125.0");

    section("error handling");
    check(codec_set(bcl, buf, "no_such_field", 1.0) == -1, "unknown field -> -1");
    /* 1 字节字段最大 255，300 超范围 */
    check(codec_set(bcl, buf, "mode", 300.0) == -2, "out of field range -> -2");

    section("hex helpers");
    n = util_parse_hex("A0 0F E2 04 01 05 1E 00", tmp, (int)sizeof(tmp));
    check(n == 8, "parse 8 bytes with spaces");
    check(tmp[0] == 0xA0 && tmp[7] == 0x00, "parsed values correct");

    n = util_parse_hex("A00FE20401051E00", tmp, (int)sizeof(tmp));
    check(n == 8, "parse 8 bytes without spaces");

    check(util_parse_hex("A0 0G", tmp, (int)sizeof(tmp)) < 0, "reject bad char");
    check(util_parse_hex("A00", tmp, (int)sizeof(tmp)) < 0, "reject odd length");

    /* 缓冲区太小必须被拒绝，不能越界写 */
    check(util_parse_hex("AA BB CC DD", tmp, 2) < 0, "reject when buffer too small");

    section("byte order");
    check(util_is_little_endian() == 1, "host is little-endian (x86/ARM)");
    {
        uint8_t raw[2];
        raw[0] = 0x4C;
        raw[1] = 0x1D;
        check(util_get_le(raw, 0, 2) == 7500u, "get_le(4C 1D) = 7500 (750.0 V)");
    }

    printf("\n----------------------------------------\n");
    printf("total: %d, failed: %d\n", g_total, g_failed);

    if (g_failed == 0) {
        printf("ALL TESTS PASSED\n");
        return 0;
    }
    printf("%d TEST(S) FAILED\n", g_failed);
    return 1;
}
