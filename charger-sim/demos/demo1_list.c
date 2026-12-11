/*
 * ============================================================
 *  demo1 —— 命令：--list
 * ============================================================
 *  对应真实项目：main.c 的 cmd_list() + protocol.c 的报文表
 *
 *  干的事只有一件：把表里的每一条，挨个打印出来。
 *
 *  运行： demo1_list.exe
 */

#include <stdio.h>

/* 一条报文需要知道的 5 项信息 */
typedef struct {
    const char *name;      /* 报文名 */
    unsigned int id;       /* CAN ID */
    int dlc;               /* 数据长度 */
    char owner;            /* 'C' 充电机 / 'B' BMS */
    int field_count;       /* 有几个字段 */
} Msg;

int main(void)
{
    /* 这就是"表"：9 条报文，一条一行 */
    Msg table[9] = {
        { "CHM", 0x1801F100u, 8, 'C', 1 },
        { "BHM", 0x1801F200u, 8, 'B', 2 },
        { "CRM", 0x1802F100u, 8, 'C', 1 },
        { "BRM", 0x1802F200u, 8, 'B', 2 },
        { "BCP", 0x1803F200u, 8, 'B', 3 },
        { "CML", 0x1803F100u, 8, 'C', 2 },
        { "BCL", 0x1804F200u, 8, 'B', 5 },
        { "CCS", 0x1804F100u, 8, 'C', 2 },
        { "CST", 0x1805F100u, 8, 'C', 1 }
    };

    int n = 9;      /* 一共几条 —— 真实项目里用 proto_count() 问出来 */
    int i;

    printf("--- --list 就是把这张表挨个念一遍 ---\n\n");
    printf("%-6s %-12s %-5s %-7s %s\n", "NAME", "ID", "DLC", "OWNER", "FIELDS");
    printf("------------------------------------------------------\n");

    for (i = 0; i < n; i++) {
        printf("%-6s 0x%08X   %-5d %-7c %d\n",
               table[i].name,
               table[i].id,
               table[i].dlc,
               table[i].owner,
               table[i].field_count);
    }

    printf("\n一共 %d 条。这就是屏幕上的全部内容。\n", n);
    return 0;
}
