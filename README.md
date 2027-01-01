# STM32F407 Edge Gateway

**STM32F407 工业边缘网关——多协议数据采集与 CAN OTA 升级节点**

基于 **STM32F407ZGT6 + FreeRTOS** 的嵌入式数据采集与控制节点，支持 CAN 周期遥测/PWM 控制、UART 配置诊断、外部 Flash 参数 A/B 掉电保存，并通过独立 Bootloader 实现 **ISO-TP / UDS over CAN** 的 A/B 双槽固件升级与 IWDG 失败自动回滚。

> 当前状态：STM32 下位机业务、Bootloader、本地 CAN UDS OTA 与回滚链路已实现并实测；远程 OTA 网关（局域网 SSH/SFTP + PCAN）与 i.MX6ULL 网关部分属于后续规划。

---

## 特性

- **实时采集**
  - MPU6050 三轴加速度/角速度，100 Hz（10 ms）采样，FreeRTOS 队列 + 快照双缓冲
  - ADC1 + DMA 采集电位器与 STM32 内部温度传感器
  - TIM1 CH1（PA8）1 kHz PWM 输出，TIM2 CH1（PA5）输入捕获测频
- **通信与控制**
  - CAN2 500 kbit/s：`0x122/0x123` 周期遥测、`0x124` 远程 PWM 控制
  - USART1 115200：DMA + IDLE 接收、512 B 环形缓冲、`AA 55` 帧协议 + CRC16
  - 支持 `GET_STATUS`、`SET_REPORT_PERIOD`、`GET_DIAG` 命令
- **参数与诊断**
  - W25Q128 参数 A/B 双槽，CRC16 + 序号 + 读回校验，坏槽回退
  - AT24C02 设备 ID（`DEV1` + `0x0000F407`），DiagTask 周期校验
  - I2C 总线卡死恢复（9 个 SCL 脉冲 + STOP + 重新初始化）
  - HardFault 最小现场保存到备份 SRAM，复位后 Boot 打印 `FAULT:`
- **Bootloader / OTA**
  - 内部 Flash 分区：Boot / 元数据 / App A / App B
  - 48 字节大端追加式元数据（CRC32 保护），`PENDING → TRIAL → CONFIRMED/ROLLBACK` 状态机
  - 槽校验：MSP、Reset_Handler/Thumb、大小范围、整包 CRC32
  - ISO-TP（SF/FF/FC/CF、SN、BS、STmin、FC 超时）+ UDS（`0x10/0x11/0x3E/0x34/0x36/0x37`）
  - IWDG 约 4 s 试运行保护：新 App 健康自检通过才确认，否则自动回滚旧槽
  - 备份 SRAM 升级请求：App 收到 `0x7E0 "BOOT"` → 软复位进 Boot
- **主机工具（Python）**
  - `pack_app.py`：Intel HEX 解析、向量表/槽范围校验、bin 生成、CRC32
  - `ota_tool.py`：PCAN + ISO-TP/UDS 本地 CAN 升级
  - `can_capture.py`：PCAN 抓包与 10 ms 周期统计
  - `protocol_test.py` / `uart_debugger.py`：UART 协议测试与串口调试

---

## 硬件与引脚

| 资源 | 配置 |
|---|---|
| MCU | STM32F407ZGT6（Cortex-M4F，1 MB Flash，128 KB SRAM，野火霸天虎 V2） |
| 时钟 | HSI 16 MHz → PLL 168 MHz；HCLK=168 MHz，PCLK1=42 MHz，PCLK2=84 MHz；Flash Latency 5 |
| USART1 | PA9 TX / PA10 RX，115200 8N1，DMA2 Stream2 Channel4 RX |
| I2C1 | PB8 SCL / PB9 SDA，100 kHz（开漏），MPU6050 + AT24C02 |
| SPI1 | PB3 SCK / PB4 MISO / PB5 MOSI，PG6 软件 CS，Mode 3，5.25 MHz（W25Q128） |
| TIM1 PWM | PA8 AF1，Prescaler=167，Period=999，1 kHz，CCR 0..1000 |
| TIM2 输入捕获 | PA5 AF1，Prescaler=83，1 MHz 计数，上升沿测频 |
| ADC1 | PB0 ADC1_IN8（电位器）+ 内部温度；12 位；DMA2 Stream0 Channel0 |
| CAN2 | PB12 RX / PB13 TX，AF9，500 kbit/s（Prescaler=6、BS1=10、BS2=3、SJW=1） |
| LED | PF6 推挽输出，低电平点亮 |
| 备份 SRAM | `0x40024000` fault record；`0x40024100` boot request |

---

## 项目结构

```text
.
├─ README.md
├─ .gitignore
└─ test/
   ├─ protocol_test.py             # UART 协议/坏 CRC/压力测试脚本
   ├─ uart_debugger.py             # 通用串口调试/自动收发脚本
   ├─ python_basics_practice.ipynb # 学习练习（非固件运行依赖）
   ├─ Test1/                       # 早期 GPIO/时钟/tick 基础实验工程
   ├─ Tset2/                       # 业务 App（FreeRTOS）
   │  ├─ Core/Inc, Core/Src
   │  ├─ Drivers/, Middlewares/
   │  ├─ MDK-ARM/Tset2.uvprojx     # Targets: Tset2 / App_A / App_B
   │  ├─ Tset2.ioc
   │  ├─ py/                       # pack_app.py / ota_tool.py / can_capture.py
   │  └─ docs/                     # 项目全貌、协议帧表、UDS 指南、面试整理等
   └─ Test2_Boot/                  # Bootloader（裸机）
      ├─ Core/Inc, Core/Src
      ├─ Drivers/
      ├─ MDK-ARM/Test2_Boot.uvprojx # Target: Test2_Boot
      ├─ Test2_Boot.ioc
      └─ EWARM/
```

详细架构、OC/OTA 状态机、逐文件说明与日志速查见：

- `test/Tset2/docs/project_full_overview.md`
- `test/Tset2/docs/phase_a_frame_table.md`

---

## 内部 Flash 布局

| 区域 | 地址范围 | 大小 | 说明 |
|---|---:|---:|---|
| Bootloader | `0x08000000 – 0x0800FFFF` | 64 KB（扇区 0–3） | 禁止升级擦写 |
| 元数据 | `0x08010000 – 0x0801FFFF` | 64 KB（扇区 4） | 48 B/条 × 1365 条，追加式日志 |
| App A | `0x08020000 – 0x0803FFFF` | 128 KB（扇区 5） | `App_A` 链接目标 |
| App B | `0x08040000 – 0x0805FFFF` | 128 KB（扇区 6） | `App_B` 链接目标 |
| 保留 | `0x08060000 – 0x080FFFFF` | 640 KB（扇区 7–11） | Boot 擦写白名单禁止访问 |

### OTA 状态机

```text
CONFIRMED(A)
   │ 0x34 擦非活动槽 + 0x36 写入 + 0x37 整包 CRC32 校验通过
   ▼
PENDING(active=A, pending=B)
   │ 复位；Boot 校验候选槽通过，先持久化 TRIAL
   ▼
TRIAL(active=A, pending=B) ── 启动 IWDG(约4s) ──► 跳转 B
   │                                         │
   │ App 健康自检通过写 CONFIRMED(B)          │ 未确认 / IWDG 复位
   ▼                                         ▼
CONFIRMED(B)                         ROLLBACK → CONFIRMED(A) → 跳转 A
```

---

## 快速开始

### 环境要求

- Keil MDK 5，ARM Compiler 5（ARMCC V5.06 update 7，`uAC6=0`）
- STM32F407 开发板 + SWD 调试器（首次烧录/救砖）
- USB-CAN 适配器（PCAN，500 kbit/s）
- Python 3.9+：`python-can`（上位机 OTA/抓包）、`pyserial`（协议测试/串口调试）

### 编译

| 工程 | Keil 工程 | Target | 产物 |
|---|---|---|---|
| Bootloader | `test/Test2_Boot/MDK-ARM/Test2_Boot.uvprojx` | `Test2_Boot` | `MDK-ARM/Test2_Boot/Test2_Boot.hex` |
| App A | `test/Tset2/MDK-ARM/Tset2.uvprojx` | `App_A` | `MDK-ARM/Tset2/Tset2_AppA.hex` |
| App B | `test/Tset2/MDK-ARM/Tset2.uvprojx` | `App_B` | `MDK-ARM/Tset2/Tset2_AppB.hex` |

`Tset2` Target 为独立全片调试目标（`0x08000000`）；OTA 使用 `App_A`/`App_B` 目标。

### 打包镜像

```powershell
cd E:\stmf407\Project\test\Tset2
python py\pack_app.py
```

`pack_app.py` 读取 `MDK-ARM/Tset2/Tset2_AppA.hex` / `Tset2_AppB.hex`，输出连续 bin 到 `E:\stmf407\releases\app_slots_20261218\app_a.bin` / `app_b.bin`，并校验 Intel HEX、槽地址范围、MSP/Reset/Thumb 位与整包 CRC32。

### CAN OTA 升级

1. 用 PCAN 连接 STM32 CAN2（CANH/CANL，两端 120 Ω 终端合理），确认 500 kbit/s 能看到 `0x122/0x123`。
2. **关闭 PCAN-View**（释放 PCAN 设备）；串口助手打开 USART1 115200 观察 Boot/App 日志。
3. 在 `test/Tset2` 目录运行：

```powershell
python py\ota_tool.py --target A
python py\ota_tool.py --target B
python py\ota_tool.py --target A --pack-only
python py\ota_tool.py --target A --hex path\to\custom.hex
```

脚本流程：打包 → 打开 PCAN → 发 `0x7E0 "BOOT"` 让当前 App 软复位进 Boot → `10 02` 进编程会话 → `34 00 44 <base> <size>` 擦非活动槽 → 循环 `36` 每块 256 B（ISO-TP FF/FC/CF）→ `37 <CRC32>` 整包校验并写 PENDING → `11 03` 复位 → Boot `PENDING → TRIAL → 跳转新槽` → 新 App 自检确认 `CONFIRMED`。

### CAN 周期测量

```powershell
python py\can_capture.py
```

抓取 20 s 数据写入 `docs/can_capture_10ms_20261216.csv`，输出 `0x123` 帧间隔统计。

### UART 协议测试

```powershell
python test\protocol_test.py --help
python test\uart_debugger.py --help
```

---

## 实测结果

| 项目 | 结果 |
|---|---|
| CAN 10 ms 周期 | 20 s 抓包 2000 帧（`0x123`），平均 9.966 ms，标准差 0.022 ms，绝对偏差 P99 0.058 ms，最大 0.158 ms（PCAN 硬件时间戳） |
| 当前活动槽 | App A：`size=40180 (0x9CF4)`，`CRC32=0xBDF2D46E`，`MSP=0x20005718`，`Reset=0x08020279`，`CONFIRMED` |
| 备份槽 | App B：`size=40180`，`CRC32=0x69AB2AB4`，`MSP=0x20005718`，`Reset=0x08040279` |
| 双向 OTA | B→A、A→B 均成功并确认 `APP CONFIRM ... state=CONFIRMED` |
| IWDG 失败回滚 | 旧 App_A（`36868 / 0x3B142889`）刷入后不确认/不喂狗，约 4 s 后 `RESET: ... iwdg=1`，Boot `ROLLBACK: append seq=36 state=CONFIRMED(B) -> OK` 并跳回 App_B |
| 恢复现代 A | 再次 `ota_tool.py --target A` 恢复现代 App_A，`PENDING→TRIAL→CONFIRMED(A)`，业务正常 |
| HardFault 记录 | App HardFault 现场写入备份 SRAM，复位后 Boot 打印 `FAULT:` 并清除 |
| I2C 恢复 | 启动 `I2C1 recover OK`，复位打断 I2C 后 MPU6050/AT24C02 正常 |
| 参数持久化 | `CFG: loaded period=10 from B seq=22`；坏槽回退已测 |

---

## 已知限制与后续计划

- 远程 OTA 网关（第二台电脑经局域网 SSH/SFTP → 接 PCAN 的网关调用同一 `ota_tool.py`）未实现；i.MX6ULL/Linux 网关部分未实现。
- UDS 未实现 `0x22` 读版本/槽状态、`0x27` 台架授权、`0x31` 例程控制；`0x37` 为项目自定义 `37 + CRC32`。
- CRC32 仅用于完整性检错，无固件签名/安全启动/防回滚版本策略。
- 待补测试：坏 CRC `0x37` 负响应专项、128 KiB 槽容量压力测试、下载中途真实掉电/断链矩阵、远程 OTA 全链路。
- Boot 每个 `TransferData` 会全量打印 258 字节 `ISOTP MF RX`/`UDS RX`，后续可改摘要打印；CAN 发送等待邮箱采用 100 ms 忙等，后续可改非阻塞/中断发送。
- 元数据扇区最多 1365 条记录且无 GC，当前 `next_free=44`。
- 首次元数据初始化常量仍为旧 App_A 参数（`36868 / 0x3B142889`），仅元数据扇区全空时使用。

---

## License

本项目用于学习、毕业设计与实习展示。第三方代码（STM32 HAL、CMSIS、FreeRTOS）版权归各自作者/组织所有，遵循其原始许可证；`test/Tset2/Drivers`、`test/Tset2/Middlewares`、`test/Test2_Boot/Drivers` 中保留原始 LICENSE 文件。
