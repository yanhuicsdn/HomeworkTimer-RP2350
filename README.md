# HomeworkTimer for RP2350-Touch-LCD-3.49

把 [HomeworkTimer ESP32-S3 版](https://github.com/doublemarkpro/HomeworkTimer-ESP32-S3-Touch-LCD-3.49)
移植到微雪 **RP2350-Touch-LCD-3.49** 的离线作业计时器。

使用 Raspberry Pi Pico SDK 2.3.1 和 LVGL 9.3.0，不依赖 ESP-IDF、Arduino 或外接 PSRAM。
屏幕物理分辨率 172×640，界面横屏 640×172。

> 开发验证版本：已完成交叉编译、烧录校验，用户已确认实机显示正常。
> 锁屏背光极性已修正；最新解锁流程、扬声器及电池供电仍需实机验收。
> **学习记录、闹钟和设置目前仅保存在 RAM，重启或断电会丢失。**

## 功能

- 语文、数学、英语与休息计时，暂停、继续和完成记录。
- 本周/上周统计、课程表、学习闹钟及稍后 5 分钟提醒。
- 中文触摸界面、亮度/音量/专注时长设置。
- RTC 时间、电池电压与电量显示。
- 电源键锁屏/唤醒、屏幕长按解锁、长按电源键关机。
- ES8311 + PIO I2S 提示音；音频初始化失败仍保留屏幕提醒。

RP2350 无 Wi-Fi，已移除联网配网、天气及网络自动校时。
USB 图标表示 USB CDC 主机连接，不是专用充电状态检测。

## 硬件

仅针对 [微雪 RP2350-Touch-LCD-3.49](https://www.waveshare.com/wiki/RP2350-Touch-LCD-3.49)，
不要直接用于 ESP32-S3 或其他尺寸的开发板。

| 模块 | 连接 / 实现 |
| --- | --- |
| 主控 | RP2350B，16 MiB Flash，520 KiB SRAM |
| LCD | AXS15231B，QSPI：CLK 20、D0–D3 21–24、CS 25、RST 34 |
| 背光 | PWM 36、BL_EN 37；亮度控制需注意反向反馈电路 |
| 触摸 | I2C0：SDA 32、SCL 33、INT 11 |
| RTC / Codec | I2C1：SDA 6、SCL 7；地址分别为 0x51 / 0x18 |
| 音频输出 | DATA 1、BCLK 4、LRCLK 5；功放使能 GPIO0 |
| 电源 | SYS_OUT 38、SYS_EN 39 |
| 电池采样 | ADC GPIO40，外部分压倍率 3 |

本板没有外接 PSRAM。显示使用 15,360 字节 LVGL 绘制缓冲，加一个
220,160 字节物理帧缓冲；局部绘制先旋转合成，再通过 QSPI 一次发送整帧。
不能直接将旋转后的小矩形独立传给此屏幕，否则可能出现残影/错位。

## 获取与构建

依赖 Git、CMake、Make 或 Ninja、完整的 Arm GNU `arm-none-eabi` 工具链
（必须包含 newlib 标准头文件与库）。本机已验证 Arm GNU Toolchain 14.2.Rel1。

```sh
git clone --recurse-submodules https://github.com/yanhuicsdn/HomeworkTimer-RP2350.git
cd HomeworkTimer-RP2350

mkdir -p "$HOME/pico"
git clone --branch 2.3.1 --depth 1 --recurse-submodules \
  https://github.com/raspberrypi/pico-sdk.git "$HOME/pico/pico-sdk"

export PICO_SDK_PATH="$HOME/pico/pico-sdk"
bash tools/build.sh
```

若已有 SDK，直接指定 `PICO_SDK_PATH`。已有非递归克隆则先运行
`git submodule update --init --recursive`；LVGL 子模块锁定到 v9.3.0。

构建脚本优先使用项目下
`.tools/arm-gnu-toolchain-14.2.rel1-darwin-x86_64-arm-none-eabi/`，否则使用 SDK
查找到的工具链。也可显式指定：

```sh
bash tools/build.sh -DPICO_TOOLCHAIN_PATH=/path/to/arm-gnu-toolchain
```

产物在 `build/firmware/`：`HomeworkTimer-RP2350.uf2`、`.elf`、`.bin`。
首次构建可能自动下载用于生成 UF2 的 picotool，需要网络。

## 烧录与操作

先备份已有固件。按住 BOOT、短按 RESET 进入 BOOTSEL，将生成的 `.uf2`
复制到设备出现的 USB 磁盘（通常名为 `RP2350`）。该操作会覆盖设备上的现有程序。

如果本机安装了带 USB 支持的 picotool，也可以运行：

```sh
picotool load -v -x build/firmware/HomeworkTimer-RP2350.uf2 -f
```

- 短按实体电源键：锁屏或唤醒锁屏页。
- 亮屏后按住右侧“长按解锁”约 1 秒，**松手后**解锁；短按不能解锁。
- 锁屏页亮起 15 秒仍未解锁，会再次熄屏。
- 长按实体电源键约 5 秒：释放电源保持，不是解锁操作。
- 计时至少 1 秒后点击“完成本科”才计入统计；暂停不会保存，无需计满设定时长。
- 周报时长按分钟四舍五入，不足 30 秒显示 0 分钟，但完成段数仍会增加。
- 学习记录目前仅保存在 RAM，重启、断电或重新烧录后会清空。

## USB 串口

Python 3 工具仅使用标准库，不需要 pyserial。自动选择唯一的
`/dev/cu.usbmodem*`；多设备或 Linux 下使用 `--port` 指定串口。

```sh
python3 tools/serial_console.py --command status --seconds 12
python3 tools/serial_console.py --command 'time 2026-12-04 20:00:00'
python3 tools/serial_console.py --command beep --seconds 3
python3 tools/serial_console.py --command stop
python3 tools/serial_console.py --command 'touch on' --seconds 32
python3 tools/serial_console.py --port /dev/ttyACM0 --command status
```

请将示例时间替换为当前本地时间。设备不联网自动校时；首次无效 RTC 时间
以固件编译时间初始化。`status` 输出 RTC、电池、LVGL 内存和整帧传输统计。
驱动显示 `audio ready` 不代表已确认扬声器实际发声。
`touch on` 开启 30 秒触摸诊断，输出物理/逻辑坐标与读取错误计数；
`touch off` 可提前关闭。触摸使用单点 8 字节数据包，短暂丢点不会立即拆断拖动，
持续通信异常会取消本次手势而不是触发点击。
单点模式下，成功读取但触点数不是 1 的数据包按无触点处理，避免松手后仍被判定为按下。

## 目录

```text
app/       应用、LVGL UI、显示/电源/RTC/电池/音频 HAL、字体与图标
boards/    Pico SDK 板级定义
lib/       微雪硬件驱动与固定版本 LVGL 子模块
tools/     构建与串口工具
```

`build/`、`.tools/` 以及本机交接记录、固件备份不进入版本控制。
`lib/PSRAM`、`lib/PCF85063A`、`lib/QMI8658` 是保留的厂商参考代码，当前构建未链接。

## 来源与许可

- 上游应用：[HomeworkTimer](https://github.com/doublemarkpro/HomeworkTimer-ESP32-S3-Touch-LCD-3.49/tree/a9f9029b35edd1d3eadf66b3b24d596c17092cdb)，保留原 MIT 许可，见 `LICENSE`。
- 硬件驱动来自微雪官方示例，保留各源文件中的许可声明。
- LVGL v9.3.0 遵循其子模块内的 `LICENCE.txt` 和第三方许可说明。
- Pico SDK 遵循自身许可证；本仓库未复制 SDK。
- 中文字体与图标沿用上游。字体生成参数见 `app/ui_font*.c`；部分引用
  Windows `simhei.ttf`，上游未附单独字体许可，不能据应用 MIT 许可推定这些字体素材也为 MIT。
