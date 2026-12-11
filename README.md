# charger-sim

基于 GB/T 27930《电动汽车非车载传导式充电机与电池管理系统之间的通信协议》的报文模拟与测试工具，C 语言实现。

用于在缺少真实 BMS 硬件的条件下，模拟电池管理系统向充电桩发送符合协议的 CAN 报文，验证充电桩的协议交互与异常处理行为。

---

## 功能

- **9 种充电报文**：覆盖握手、辨识、参数配置、充电、结束 5 个阶段
- **编解码**：物理值 ⇄ 8 字节报文数据，支持分辨率、偏移量、小端字节序
- **场景模拟**：正常充电流程 + 2 个异常场景（握手超时、电压越限）
- **断言校验**：发送后回读报文并与期望值比对，输出 PASS / FAIL 及错误统计
- **单元测试**：28 条断言覆盖编解码边界

---

## 快速开始

### Linux / macOS

```bash
make            # 编译
make test       # 单元测试
make run        # 跑正常场景
```

### Windows（Visual Studio）

打开 `charger-sim.sln`，生成 x64 Release；或双击 `build_msvc.bat`。

### Windows（MinGW）

```bash
build.bat
```

---

## 命令

### `--list` 列出支持的报文

```text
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

### `--decode` 解码一帧报文

```text
$ ./charger-sim --decode BCL A0 0F E2 04 01 05 1E 00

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

最后一行的 `power` 是交叉校验：电压 × 电流超出 480 kW 时标记为 `SUSPICIOUS`，用于发现字节序或分辨率配置错误。

### `--encode` 按字段值编码

```text
$ ./charger-sim --encode BCL req_volt=400 req_curr=125

message : BCL   id=0x1804F200
raw     : A0 0F E2 04 00 00 00 00
--------------------------------------------------
  req_volt     byte[0] len=2  raw=4000    value=   400.000 V
  req_curr     byte[2] len=2  raw=1250    value=   125.000 A
  mode         byte[4] len=1  raw=0       value=     0.000
  status       byte[5] len=1  raw=0       value=     0.000
  total_min    byte[6] len=2  raw=0       value=     0.000 min
--------------------------------------------------
```

未指定的字段保持 0。

### `--run` 跑场景

```text
$ ./charger-sim --run normal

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
  [ OK ] BCL.req_volt           400.000
  [ OK ] BCL.req_curr           125.000
  [ OK ] CCS.out_volt           400.000
  [ OK ] CCS.out_curr           125.000
  [ OK ] CCS follows BCL (voltage)
  [ OK ] CCS follows BCL (current)
  [INFO] power = 50.0 kW

RESULT: PASS   (9 frames, 0 errors)
```

可用场景：

| 场景 | 说明 |
|---|---|
| `normal` | 完整充电流程，9 帧，全部校验通过 |
| `timeout` | 桩发 CHM 后电池不回 BHM，验证握手超时判定 |
| `overshoot` | 电池上报电压超出桩的输出能力，验证越限保护 |

两个异常场景的输出：

```text
$ ./charger-sim --run timeout

== scenario: timeout  (BMS never answers BHM) ==

[  0.000s] C -> B   CHM  01 00 00 00 00 00 00 00
[  5.000s] C -> -   (no BHM within 5000 ms, charger aborts)

-- checkpoints --
  [ OK ] handshake timeout reached
  [ OK ] charging never started

RESULT: PASS   (1 frame, 0 errors)
```

```text
$ ./charger-sim --run overshoot

== scenario: overshoot  (BHM reports 1200 V > 1000 V limit) ==

[  0.000s] C -> B   CHM  01 00 00 00 00 00 00 00
[  0.250s] B -> C   BHM  01 E0 2E 00 00 00 00 00

-- checkpoints --
  [ OK ] BHM.max_volt           1200.000
  [ OK ] value exceeds protocol limit
  [INFO] charger should reject: 1200.0 V > 1000.0 V

RESULT: PASS   (2 frames, 0 errors)
```

### `--endian` 字节序演示

```text
$ ./charger-sim --endian

host byte order : little-endian
raw bytes       : A0 0F
--------------------------------------------------
read as little  : 0x0FA0 = 4000   x 0.1 =    400.0 V
read as big     : 0xA00F = 40975  x 0.1 =   4097.5 V
--------------------------------------------------
expected        : 400.0 V   (raw 4000)

lesson: the same two bytes decode to 400.0 V or 4097.5 V
        depending on byte order. never guess -- check the spec.
```

---

## 协议实现范围

| 阶段 | 报文 | 发送方 | 内容 |
|---|---|---|---|
| 握手 | CHM | 充电机 | 协议版本 |
| 握手 | BHM | BMS | 协议版本、最高允许电压 |
| 辨识 | CRM | 充电机 | 辨识结果 |
| 辨识 | BRM | BMS | 电池类型、容量 |
| 参数配置 | BCP | BMS | 最高电压、最大电流、SOC |
| 参数配置 | CML | 充电机 | 桩的最大输出能力 |
| 充电 | BCL | BMS | 需求电压、需求电流、模式 |
| 充电 | CCS | 充电机 | 实际输出电压、电流 |
| 结束 | CST | 充电机 | 中止原因 |

报文 ID 采用 29 位扩展帧，数据场 8 字节，字节序为小端（Intel）。

---

## 设计要点

### 1. 表驱动

报文结构用一张表描述，加新报文只改 `protocol.c` 的 `proto_init()`，其余代码不动：

```c
m = new_msg("BCL", 0x1804F200u, 8, 'B');
add_field(m, "req_volt", 0, 2, 0.1, 0.0, "V");
add_field(m, "req_curr", 2, 2, 0.1, 0.0, "A");
```

参数依次为：字段名、起始字节、字节长度、分辨率、偏移量、单位。这相当于把 DBC 文件的内容内嵌到代码中。

### 2. 小端编解码

不依赖 CPU 字节序，手工移位实现：

```c
/* 字节 -> 整数 */
for (i = 0; i < len; ++i)
    value |= ((uint32_t)buf[pos + i]) << (8 * i);

/* 整数 -> 字节 */
for (i = 0; i < len; ++i)
    buf[pos + i] = (uint8_t)((value >> (8 * i)) & 0xFFu);
```

若改用 `memcpy` 直接搬字节，结果将依赖运行平台架构。

### 3. 编码公式

```c
/* 物理值 -> 原始整数（四舍五入） */
raw = (uint32_t)((value - offset) / res + 0.5);

/* 原始整数 -> 物理值 */
value = (double)raw * res + offset;
```

### 4. 断言与交叉验证

发送后回读报文，与期望值比对，错误计入 `Sim.errors`，最后统一输出 PASS / FAIL 并返回对应退出码，便于接入 CI。

此外用物理常识做交叉校验：电压 × 电流超过 480 kW 时标记为 `SUSPICIOUS`，用于发现字节序或分辨率配置错误。

---

## 目录结构

```text
charger-sim/
├── include/
│   ├── protocol.h      报文与字段的数据结构定义
│   ├── codec.h         编解码接口
│   ├── util.h          工具函数（十六进制、小端读写）
│   └── simulate.h      场景模拟接口
├── src/
│   ├── main.c          命令行入口与分发
│   ├── protocol.c      9 种报文的定义表
│   ├── codec.c         物理值与字节的相互转换
│   ├── simulate.c      场景模拟与断言
│   └── util.c          工具函数实现
├── test/
│   └── test_codec.c    编解码单元测试
├── Makefile
└── charger-sim.sln     Visual Studio 工程
```

---

## 已知限制

- **仅支持单帧报文**（数据场 ≤ 8 字节），未实现 J1939 传输协议（TP），因此无法承载 VIN 等超过 8 字节的字段
- **不接入真实 CAN 硬件**，发送动作以终端打印替代；接入 Linux socketcan 后可将 `send_msg` 中的打印替换为 socket 写入
- **无日志落盘**，输出仅到终端
- 报文定义依据协议整理，字段为简化实现，未覆盖标准中全部信号

---

## 环境

- 编译器：GCC（C99）或 MSVC（C89 + 部分 C99）
- 无第三方依赖

```bash
# Linux
sudo apt install -y build-essential

# Windows
# 安装 Visual Studio（含"使用 C++ 的桌面开发"工作负载）或 MinGW-w64
```
