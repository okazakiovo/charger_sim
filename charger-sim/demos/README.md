# 教学 demo —— 6 条命令，拆成 6 个独立小程序

每条命令单独一个 `.c`，**七八十行，能一口气读完**。
读完再回头看 `src\` 下面的大项目，就顺了。

---

## 对应关系

| demo | 对应命令 | 对应真实项目里的代码 |
|---|---|---|
| `demo0_argv.c` | 任意命令行 | `main.c` 的 `main()` —— 命令行怎么被切开、怎么分发 |
| `demo1_list.c` | `--list` | `main.c` 的 `cmd_list()` —— 遍历表打印 |
| `demo2_decode.c` | `--decode` | `codec.c` 的 `codec_get()` —— 字节 → 物理值 |
| `demo3_encode.c` | `--encode` | `codec.c` 的 `codec_set()` —— 物理值 → 字节 |
| `demo4_run.c` | `--run normal` | `simulate.c` 的 `run_normal()` —— 时间线 + 断言 |
| `demo5_endian.c` | `--endian` | `util.c` 的 `util_get_le()` —— 小端 vs 大端 |

---

## 怎么运行

```
① 双击 build.bat      → 编译，生成 6 个 exe
② 双击 run_all.bat    → 依次运行 6 个，每个停下等你按键
```

---

## 建议阅读顺序

```
demo0  → 先搞懂 argc / argv，这是一切入口
demo2  → 解码，最核心（8 字节怎么变成 400V）
demo3  → 编码，就是 demo2 反过来
demo1  → 最简单，表 + 循环
demo5  → 字节序，配合 demo2 看
demo4  → 最后看，把前面全串起来
```

---

## 每个 demo 里只有 2~3 个关键点

| demo | 要看的地方 |
|---|---|
| 0 | `strcmp(argv[1], "--decode")` —— 分发 |
| 1 | `for (i = 0; i < n; i++)` —— 遍历表 |
| 2 | `raw = raw + buf[start+i] * (1 << (8*i))` —— **小端拼整数** |
| 3 | `buf[start+i] = (raw >> (8*i)) & 0xFF` —— **小端拆字节** |
| 4 | `printf("[%3d.%03ds] ...")` + 最后那个 `if (ccs_v == bcl_v)` |
| 5 | `buf[0] + buf[1]*256` 和 `buf[0]*256 + buf[1]` 的差别 |

**demo2 和 demo3 那两行，是整个项目的核心。**

---

## 一个注意点

demo 的输出是中文（UTF-8 编码）。

- 用 `run_all.bat` 跑 → 正常显示（脚本里设了 `chcp 65001`）
- **直接双击 exe** → 中文会乱码（控制台默认 GBK）

所以想看得舒服，就双击 `run_all.bat`。
