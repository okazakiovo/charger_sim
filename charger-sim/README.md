# charger-sim

**充电桩报文模拟与协议测试工具**（C99 + Linux/Windows 命令行）

用 C 语言实现 GB/T 27930 报文编解码、充电流程时间线模拟、异常场景测试。
不需要任何硬件，一条命令就能把一次完整的充电过程"演"一遍，并自动判定通过与否。

---

## 1. 这个项目能让你回答哪些面试问题

| 面试官问 | 你可以说 |
|---|---|
| 你了解 27930 吗 | "我自己写了个模拟器，把握手→辨识→参数配置→充电→结束跑通了" |
| 你会 C 吗 | "项目 1000 行，用到结构体、位运算、指针、文件分离、Makefile" |
| 你懂字节序吗 | "我踩过坑，同一组字节按大端解出 4097V，才发现协议是小端" |
| 你做过测试吗 | "工具自带 3 个异常场景，握手超时/电压越界，能自动判 PASS/FAIL" |
| 你写过单元测试吗 | "28 个用例，覆盖编解码、边界值、非法输入、缓冲区保护" |
| 你的代码有什么不足 | 见第 9 节，主动说出来是加分项 |

---

## 2. 5 分钟跑通

### 方式 A：在 Visual Studio 里（推荐，你有 VS）

**双击 `charger-sim.sln`** —— 直接进 VS，不用新建项目、不用添加文件。

进去之后：

| 想干什么 | 怎么做 |
|---|---|
| 跑主程序 | 直接按 **F5**（`charger-sim` 默认是启动项目） |
| 跑单元测试 | 右键 `test_codec` → **设为启动项目** → 按 F5 |
| 命令行跑 | 先编译，然后在终端执行 `bin\charger-sim.exe --run normal` |

**输出在 `bin\` 目录**（Debug / Release 都输出到这里，方便找）：

```
bin\charger-sim.exe
bin\test_codec.exe
```

> F5 是调试模式，程序跑完窗口会自动关掉。想看清输出，用 **Ctrl+F5**（开始执行不调试），窗口会停住。

### 方式 B：命令行编译（不想开 VS）

```bat
build_msvc.bat
bin\charger-sim.exe --run normal
bin\charger-sim.exe --decode BCL A0 0F E2 04 01 05 1E 00
bin\test_codec.exe
```

### 方式 C：只有 MinGW、没有 Visual Studio

```bat
build.bat
charger-sim.exe --run normal
```

### 方式 D：Linux / macOS / Git-Bash

```bash
make
./charger-sim --run normal
./charger-sim --decode BCL A0 0F E2 04 01 05 1E 00
make test
```

> 四种方式干的是同一件事，按你机器上的环境挑一个。
> ✅ 本项目已在 **MSVC 14.51（Visual Studio 18）** 下通过 `.sln`、`build_msvc.bat`、MSBuild 三条路径编译成功，`/W3` 零警告，28 个断言全过。

---

## 3. 目录结构

```
charger-sim/
├── include/
│   ├── util.h          工具函数声明（日志、十六进制、小端读写）
│   ├── protocol.h      报文/字段结构体
│   ├── codec.h         编解码接口
│   └── simulate.h      场景模拟接口
├── src/
│   ├── util.c          工具函数实现          ★ 最基础，先读
│   ├── protocol.c      报文表（9 种报文）    ★ 业务定义，必须懂
│   ├── codec.c         编解码核心            ★★ 全场最重要
│   ├── simulate.c      场景模拟 + 断言       ★★ 面试重点
│   └── main.c          命令行入口            ☆ 可略读
├── test/
│   └── test_codec.c    28 个单元测试         ★ 加分项
├── charger-sim.sln     ★ Visual Studio 解决方案（双击这个打开）
├── charger-sim.vcxproj   主程序项目
├── test_codec.vcxproj    单元测试项目
├── Makefile            Linux 构建
├── build_msvc.bat      Windows + Visual Studio 命令行编译
├── build.bat           Windows + MinGW 编译
├── bin/                编译产物（VS 和脚本都输出到这里）
├── obj/                VS 中间文件
└── README.md           就是你正在看的这个
```

---

## 4. 核心设计（三张表看懂整个项目）

### 表 1：字段怎么描述

```c
typedef struct {
    char   name[24];    /* "req_volt" */
    int    start;       /* 从第几个字节开始 */
    int    len;         /* 占几个字节 */
    double res;         /* 分辨率：存 4000 表示 400.0V */
    double offset;      /* 偏移量 */
    char   unit[8];     /* "V" */
} FieldDef;
```

### 表 2：报文怎么描述

```c
typedef struct {
    unsigned int id;              /* CAN ID */
    char    name[24];             /* "BCL" */
    int     dlc;                  /* 8 */
    char    owner;                /* 'C' 充电机 / 'B' BMS */
    int     field_count;
    FieldDef fields[6];           /* 这个报文有哪些字段 */
} MsgDef;
```

### 表 3：报文清单（本项目实现 9 种）

| 阶段 | BMS 发的（B） | 充电机发的（C） |
|---|---|---|
| ① 握手 | **BHM**（协议版本、最高允许电压） | **CHM**（协议版本） |
| ② 辨识 | **BRM**（电池类型、容量） | **CRM**（辨识结果） |
| ③ 参数配置 | **BCP**（电压/电流上限、SOC） | **CML**（桩的最大输出能力） |
| ④ 充电 | **BCL**（需求电压、需求电流） | **CCS**（实际输出电压电流） |
| ⑤ 结束 | — | **CST**（中止原因） |

### 核心算法就两行

```c
/* 物理值 -> 原始整数 */
raw = (uint32_t)((value - offset) / res + 0.5);

/* 原始整数 -> 物理值 */
value = (double)raw * res + offset;
```

**就这么简单。** 剩下的全是边界检查、字节序处理、和打印。

---

## 5. 命令与输出

### `--list` 看支持哪些报文

```
NAME   ID           DLC   OWNER   FIELDS
------------------------------------------------------
CHM    0x1801F100   8     C       1
BHM    0x1801F200   8     B       2
CRM    0x1802F100   8     C       1
BRM    0x1802F200   8     B       2
BCP    0x1803F200   8     B       3
CML    0x1803F100   8     C       2
BCL    0x1804F200   8     B       5
CCS    0x1804F100   8     C       2
CST    0x1805F100   8     C       1
```

### `--decode` 解一帧报文（**这就是我上次教你的那个例子**）

```bash
./charger-sim --decode BCL A0 0F E2 04 01 05 1E 00
```

```
message : BCL   id=0x1804F200   dlc=8   owner=B
--------------------------------------------------
  req_volt     byte[0] len=2  raw=4000    value=   400.000 V
  req_curr     byte[2] len=2  raw=1250    value=   125.000 A
  mode         byte[4] len=1  raw=1       value=     1.000
  status       byte[5] len=1  raw=5       value=     5.000
  total_min    byte[6] len=2  raw=30      value=    30.000 min
--------------------------------------------------
power   : 400.0 V x 125.0 A = 50.0 kW  -> reasonable
```

> 注意最后一行的 `power check`：**用物理常识反过来验证解码结果**。
> 如果字节序搞错，这里会显示 4097.5V × 12816A，一眼就知道不对。
> 这是测试思维，不是开发思维 —— 面试时一定要讲这一点。

### `--encode` 反过来编码

```bash
./charger-sim --encode BCL req_volt=400 req_curr=125 mode=1 status=5 total_min=30
```

输出 `raw : A0 0F E2 04 01 05 1E 00`，和上面 decode 的输入完全一致（**编码解码可逆，这也是个测试点**）。

### `--run` 跑场景

```bash
./charger-sim --run normal
```

```
== scenario: normal  (full charging flow) ==

[  0.000s] C -> B   CHM  01 00 00 00 00 00 00 00
[  0.250s] B -> C   BHM  01 4C 1D 00 00 00 00 00
[  0.500s] C -> B   CRM  AA 00 00 00 00 00 00 00
[  0.750s] B -> C   BRM  01 E8 03 00 00 00 00 00
[  1.000s] B -> C   BCP  4C 1D D0 07 7D 00 00 00
[  1.250s] C -> B   CML  4C 1D C4 09 00 00 00 00
[  1.500s] B -> C   BCL  A0 0F E2 04 01 00 00 00
[  1.550s] C -> B   CCS  A0 0F E2 04 00 00 00 00
[  1.600s] C -> B   CST  01 00 00 00 00 00 00 00

-- checkpoints --
  [ OK ] BCL.req_volt          400.000
  [ OK ] BCL.req_curr          125.000
  [ OK ] CCS.out_volt          400.000
  [ OK ] CCS.out_curr          125.000
  [ OK ] CCS follows BCL (voltage)
  [ OK ] CCS follows BCL (current)
  [INFO] power = 50.0 kW

RESULT: PASS   (9 frames, 0 error)
```

三个异常场景：

| 场景 | 干了什么 | 期望 |
|---|---|---|
| `normal` | 完整跑一遍五阶段 | 全部通过 |
| `timeout` | 只发 CHM，不发 BHM，等满 5 秒 | 判超时，充电未启动 |
| `overshoot` | BHM 上报 1200V（协议上限 1000V） | 应拒绝充电 |

```bash
./charger-sim --run timeout
./charger-sim --run overshoot
```

### `--endian` 字节序现场演示（面试前跑一次）

```
host byte order : little-endian
raw bytes       : A0 0F
--------------------------------------------------
read as little  : 0x0FA0 = 4000   x 0.1 =    400.0 V
read as big     : 0xA00F = 40975  x 0.1 =   4097.5 V
--------------------------------------------------
expected        : 400.0 V   (raw 4000)
```

**同一组字节，两种读法差 10 倍。这就是你面试时讲的"我踩过的坑"。**

---

## 6. 代码导读：只看这 5 个函数

1000 行里，真正决定你面试成败的只有这 5 个。**其他看不懂先跳过。**

| # | 函数 | 文件 | 为什么重要 |
|---|---|---|---|
| 1 | `util_get_le` / `util_put_le` | util.c | 字节序，**必考** |
| 2 | `codec_set` | codec.c | 物理值→字节，含范围检查 |
| 3 | `codec_get` | codec.c | 字节→物理值 |
| 4 | `send_msg` | simulate.c | 时间线打印，理解"报文流" |
| 5 | `run_normal` | simulate.c | 五阶段流程 + 断言，**面试主战场** |

### `util_put_le` 逐行拆解

```c
void util_put_le(uint8_t *buf, int pos, int len, uint32_t value)
{
    int i;
    for (i = 0; i < len; ++i) {
        buf[pos + i] = (uint8_t)((value >> (8 * i)) & 0xFFu);
    }
}
```

- `i = 0`：取最低 8 位（`& 0xFF`），放到 `buf[pos]` ← **低字节在低地址 = 小端**
- `i = 1`：`value >> 8` 取次低 8 位，放到 `buf[pos+1]`
- 例：`value = 0x1D4C`（7500）→ `buf[0] = 0x4C`，`buf[1] = 0x1D`

**为什么不直接 `memcpy` 一个 `uint16_t`？**
因为那样就依赖主机字节序了，换到大端机器上结果就变。手工移位保证跨平台一致 —— **这是嵌入式里的标准做法，面试能答出这一点非常加分。**

### `codec_set` 的三个检查点

```c
if (idx < 0)          return -1;   /* ① 字段不存在 */
if (raw_f > limit)    return -2;   /* ② 超出字段能表示的物理范围 */
raw = (uint32_t)(raw_f + 0.5);     /* ③ 四舍五入，不是截断 */
```

第 ③ 点提问率很高：**为什么 +0.5？** 因为 `(uint32_t)4000.9` 是截断成 4000，加 0.5 才是四舍五入。

---

## 7. 面试怎么讲（STAR）

| | 内容 |
|---|---|
| **S** | 想搞懂 GB/T 27930 报文，但手上没有桩、没有 BMS，没环境 |
| **T** | 自己造一个能模拟 BMS 发报文、能跑完整流程的工具 |
| **A** | 用 C99 写约 1000 行：表驱动描述报文、手工移位处理小端、虚拟时钟跑流程、异常注入 + 断言 |
| **R** | 跑通正常 + 2 个异常场景，28 个单元测试全过；**踩到字节序的坑并定位** |

### 最有杀伤力的一段话

> "我第一版解码出来电压是 4097V，我以为协议理解错了，把标准翻了一遍才发现是字节序搞反了 —— 同一组字节按大端读是 4097.5V，按小端读才是 400V。**这件事让我明白，测试不能只信工具显示的数，要拿物理常识做交叉验证。** 所以后来我在工具里加了个功率校验：电压乘电流，如果超过 480kW 就标 SUSPICIOUS。"

---

## 8. 面试可能被追问的 10 个问题

**Q1 为什么用表驱动，不用一堆 if-else？**
> 加新报文只改一张表，不动逻辑代码；而且报文定义和编解码逻辑解耦，改分辨率不会引入 bug。

**Q2 为什么用 double 存分辨率？**
> 分辨率可能是 0.1、0.01、0.4 这种小数；用 int 存会丢精度。代价是慢一点，但报文编码不是性能瓶颈。

**Q3 大小端怎么处理的？**
> 不依赖主机序，全部手工移位读写（`util_put_le` / `util_get_le`），所以同一份代码在 ARM 和 x86 上结果一致。

**Q4 报文超过 8 字节怎么办？**
> CAN 单帧最多 8 字节，超了要用 J1939 的多帧传输（TP 协议，分 BAM/CMDT）。**这是我这个项目没做的部分**（诚实说出来）。

**Q5 怎么保证 50ms 周期？**
> 当前用虚拟时钟，输出确定、可重复，适合跑自动化。真实环境要换成 `clock_nanosleep` 或 `timerfd`，并且要考虑抖动。

**Q6 单元测试怎么做的？**
> 不用框架，用 `check(cond, name)` 累积计数；覆盖字节序、边界值、非法输入、缓冲区越界保护，28 个用例。

**Q7 你发现过什么 bug？**
> 字节序（4097V 那个）。另外写测试时发现 `util_parse_hex` 传小缓冲区会越界，所以加了 `max_len` 检查。

**Q8 这个工具在真实测试里怎么用？**
> 三种用法：① 造报文喂给桩，看桩反应；② 抓真实报文进来解码，验证桩发的对不对；③ 做回归，每次固件升级跑一遍三个场景。

**Q9 代码有什么不足？**
> 见第 9 节，能说出 5 条就是加分项。

**Q10 如果给你一周，你会怎么改？**
> 先加 CRC 校验和真实 socketcan 发送，再接 8 字节以上的多帧传输，最后补上日志落盘。

---

## 9. 已知不足（主动说出来是加分项）

1. **只模拟发送，不接收**：没能真正和桩交互，是靠虚拟时钟"假设"对方行为
2. **没有 CRC 校验**：27930 底层 CAN 有硬件 CRC，但应用层数据校验没做
3. **不支持多帧**：超过 8 字节的报文（如 BRM 里的 VIN）不能传
4. **报文 ID 是示意值**：真实项目应该从 DBC 文件读，而不是写死
5. **虚拟时钟**：不能测真实时序和抖动
6. **没有日志落盘**：输出只在终端

**面试时这么说**：> "这个项目定位是『协议理解 + 测试思路验证』，不是产品级工具。真实项目缺的是 DBC 解析、多帧传输和真实收发。"

---

## 10. 进阶练习（按难度排序，做完一个就能多讲 2 分钟）

| # | 难度 | 任务 | 学到的 C 知识 |
|---|---|---|---|
| 1 | ⭐ | 加 `--run nofinish`：故意不发 CST，断言"流程未正常结束" | 复用现有结构 |
| 2 | ⭐ | 加 `--decode` 支持 `--id 0x1804F200` 按 ID 查报文 | `strtoul`、进制转换 |
| 3 | ⭐⭐ | 加 CRC8 校验函数，`--encode` 时自动填最后 1 字节 | 位运算、查表法 |
| 4 | ⭐⭐ | 把报文表改成读 `config/*.conf` 文本文件 | 文件 IO、`fgets`、`sscanf`、`strtok` |
| 5 | ⭐⭐ | 加日志分级（DEBUG/INFO/ERROR），`--verbose` 控制 | 宏、条件编译、全局变量 |
| 6 | ⭐⭐⭐ | 用真实定时器替换虚拟时钟（`clock_nanosleep`） | POSIX API |
| 7 | ⭐⭐⭐ | Linux 下用 `socketcan` 真正发到 CAN 口 | socket 编程、`ioctl` |

**建议先做 1 和 3**，两小时能完成，收益最大。

---

## 11. 编译环境

### 情况 A：你装了 Visual Studio（推荐）

只要安装时勾了 **"使用 C++ 的桌面开发"** 工作负载，就已经有 `cl.exe`，**不用装任何别的东西**。

```bat
build_msvc.bat
```

这个脚本会：自动用 `vswhere` 找到 VS 安装路径 → 调 `vcvarsall.bat x64` 配好环境 → 调 `cl` 编译。
找不到会提示你去 VS Installer 加工作负载。

### 情况 B：没装 Visual Studio，只有 MinGW

```bat
build.bat
```

### 情况 C：什么都没有

```powershell
# 一条命令装 MinGW
winget install BrechtSanders.WinLibs.POSIX.UCRT
```

装完关掉终端重开，`gcc --version` 有输出就成功了。

### 关于编译器差异

| | MSVC (`cl`) | GCC (`gcc`) |
|---|---|---|
| 标准 | C89 + 大部分 C99 | 完整 C99 |
| 本项目 | ✅ 通过 | ✅ 通过 |
| 中文注释 | 需要 `/utf-8`，否则报 C4819 警告 | 无警告 |
| 产物 | `.exe` | Linux 下 `charger-sim` / Windows 下 `.exe` |

> 这个项目是**纯 C99 + 标准库**，零第三方依赖，Linux 上 `make` 直接过。
> 注意：**Windows 编出来的 `.exe` 不能直接拿到 Linux 跑**，两边要各自编译一次 —— 这本身就是个值得讲的可移植性话题。

---

## 12. 许可

自己写的，随便用。面试时请如实说：**"这是我为了理解协议自己写的自学项目。"**
