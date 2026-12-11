# 精读指南 —— 从 main 出发

> 和 `精读指南.md` 的区别：
> 那份按「依赖顺序」（先数据、再工具、最后 main），这份按「执行顺序」（从 main 一路跟下去）。
> **两版都对，挑一个顺手的。** 这份更符合直觉。

---

## 0. 核心方法：黑盒标记法

读代码最容易「卡住」的地方，是遇到一个自己不认识的函数，然后钻进去出不来。

**用这个方法绕开：**

| 规则 | 做法 |
|---|---|
| ① 只记输入输出 | `util_parse_hex(text, buf, 8)` → 「字符串变 8 字节」，够了 |
| ② 不回头、不深挖 | 当它是现成的，继续往下走 |
| ③ 全走完再拆 | 主线通了，再回头一个个拆开 |

**先看风景，再拆零件。** 反过来容易迷路。

---

## 1. 路线 A：跟 `--list`（热身，最短）

```
main()  (main.c:391)
  └─ cmd_list()  (main.c:68)
       ├─ proto_count()   ← 黑盒：返回 9
       ├─ proto_at(i)     ← 黑盒：返回第 i 条报文
       └─ printf()
```

**只有 3 个函数，链最短。** 先走这条，5 分钟，建立信心。

**过关**：能说出「它怎么知道有 9 条」「proto_at(i) 拿到的 i 是怎么变的」。

---

## 2. 路线 B：跟 `--decode`（主线，最重要）

这条跟完，你就懂这个项目的核心了。

```
main()                                main.c:391
  │  看 argv[1] == "--decode"
  └─ cmd_decode()                     main.c:118
       ├─ proto_by_name(argv[2])      ← 黑盒②：名字 → 报文定义
       ├─ util_parse_hex(...)         ← 黑盒③：字符串 → 8 字节
       ├─ util_hex(...)               ← 黑盒④：字节 → 显示串
       └─ codec_dump(m, buf)          codec.c:268
            └─ util_get_le(...)       util.c:307  ★ 必须真懂
```

### 这条路上真正需要细看的，只有一个函数

**`util_get_le`（util.c:307，6 行）**

```c
uint32_t util_get_le(const uint8_t *buf, int pos, int len)
{
    uint32_t value = 0u;
    int i;
    for (i = 0; i < len; ++i) {
        value |= ((uint32_t)buf[pos + i]) << (8 * i);
    }
    return value;
}
```

**手算一遍**：`buf = {0xA0, 0x0F}`, `pos = 0`, `len = 2`

| i | `buf[pos+i]` | `<< (8*i)` | 结果 |
|---|---|---|---|
| 0 | `0xA0` = 160 | `<< 0` | `0x00A0` |
| 1 | `0x0F` = 15 | `<< 8` | `0x0F00` |

`0x00A0 | 0x0F00 = 0x0FA0 = 4000` → 这就是 `400.0V` 的来历。

### 过关

- 能默写上面那张表
- 能说清 `<< 8` 和 `|` 各自的作用

---

## 3. 路线 C：跟 `--run`（跨文件，最长）

```
main()                          main.c:391
  └─ sim_run("normal")          simulate.c:540
       └─ run_normal()          simulate.c:282
            └─ send_msg()       simulate.c:127
                 ├─ proto_by_name()   ← 黑盒②
                 ├─ codec_set()       codec.c:75
                 │    └─ util_put_le() util.c:278  ★ 必须真懂
                 └─ printf()
```

### 这条路上真正需要细看的，也只有一个函数

**`util_put_le`（util.c:278，6 行）** —— 是 `util_get_le` 的反向：

```c
for (i = 0; i < len; ++i) {
    buf[pos + i] = (uint8_t)((value >> (8 * i)) & 0xFFu);
}
```

**手算**：`value = 4000 = 0x0FA0`

| i | `value >> (8*i)` | `& 0xFF` | 写入 |
|---|---|---|---|
| 0 | `0x0FA0` | `0xA0` | `buf[0] = A0` |
| 1 | `0x000F` | `0x0F` | `buf[1] = 0F` |

**结果 `A0 0F`。** 和 `util_get_le` 正好互为逆运算。

### 过关

- 能说出「低字节在前」为什么等于小端
- 能说出 `run_normal` 里那 6 条断言分别在验什么

---

## 4. 主线走完后，回头拆黑盒

按这个顺序，一次拆一个：

| 顺序 | 黑盒 | 位置 | 拆完能回答 |
|---|---|---|---|
| 1 | ① `proto_init()` | protocol.c:252 | 9 条报文是怎么填进数组的 |
| 2 | ② `proto_by_name()` | protocol.c:443 | 字符串怎么变成一张卡片 |
| 3 | ③ `proto_field_index()` | protocol.c:494 | 字段名怎么变成下标 |
| 4 | ④ `util_parse_hex()` | util.c:165 | "A0 0F" 怎么变成两个字节 |
| 5 | ⑤ `util_hex()` | util.c:96 | 字节怎么变回 "A0 0F" |

**每个都很短（10~40 行），而且都是纯字符串/循环，不难。**

---

## 5. 一行命令 → 一段代码 对照表

| 你敲的 | 走的路 | 关键函数 |
|---|---|---|
| `--list` | main → cmd_list → 循环打印 | `proto_count` / `proto_at` |
| `--decode` | main → cmd_decode → codec_dump | `util_parse_hex` / `util_get_le` |
| `--encode` | main → cmd_encode → codec_set | `util_put_le` |
| `--run normal` | main → sim_run → run_normal → send_msg | `codec_set` + 断言 |
| `--endian` | main → cmd_endian | `util_get_le` |

---

## 6. 进度表（可以打勾）

| # | 做什么 | 时长 | 完成 |
|---|---|---|---|
| 1 | 路线 A：`--list` 走通 | 15 min | [ ] |
| 2 | 路线 B：`--decode` 走通，手算 `util_get_le` | 45 min | [ ] |
| 3 | 路线 C：`--run` 走通，手算 `util_put_le` | 45 min | [ ] |
| 4 | 拆黑盒 ① `proto_init` | 30 min | [ ] |
| 5 | 拆黑盒 ②③ `proto_by_name` / `proto_field_index` | 20 min | [ ] |
| 6 | 拆黑盒 ④⑤ `util_parse_hex` / `util_hex` | 30 min | [ ] |
| 7 | 单步调试 `codec_get` 走一遍 | 20 min | [ ] |

**总共约 3.5 小时。分 3 天，每天 1 小时。**

---

## 7. 单步调试（最有用的加速器）

比读十遍快十倍。

```
① 右键 charger-sim → 属性 → 调试 → 命令参数填：
   --decode BCL A0 0F E2 04 01 05 1E 00

② 打开 src\codec.c，在第 225 行（raw = util_get_le(...)）左边点一下 → 红点

③ 按 F5

④ 悬停 f->res → 看到 0.1
   按 F10  → 悬停 raw → 看到 4000
   再按 F10 → 到第 240 行，悬停 *value → 看到 400.0
```

---

## 8. 卡住了怎么办

| 症状 | 怎么办 |
|---|---|
| 某个函数看不懂 | **跳过，先当黑盒**，主线要紧 |
| 某行看不懂 | 问三件事：取数据？存数据？判断？（见旧指南第 3 节） |
| 完全读不下去 | 别看代码，去跑 `demos\run_all.bat`，先看结果 |
| 不知道自己在哪 | 回到 main，重新跟一条命令 |

---

## 9. 一行总结

> **从 main 进，跟一条命令，遇到不认识的就当黑盒，走到底再回头拆。**
> **路上真正需要死磕的，只有 `util_get_le` 和 `util_put_le` 这两个 6 行的函数。**
