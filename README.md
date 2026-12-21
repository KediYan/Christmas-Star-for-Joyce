# 婷婷喜乐圣诞星 Christmas Star of Joy

为 **Joyce 婷婷** 制作的开源圣诞星 🎄，祝天下所有有缘人圣诞快乐，Wish all lovely couples a very merry Christmas ❤️

## 项目概览

- **星体：** 六角星 PCB，尖到尖 150 mm，150 颗 RGB 可寻址灯珠排成 5 圈嵌套的星形
- **底座：** 70 mm 圆形 PCB，装一块 Seeed XIAO ESP32-S3；底座负责开关 LED 电源、限流，并测量 USB 电压
- **外壳：** 3D 打印，共 4 件
- **供电：** XIAO 的 USB-C 口给整颗星供电，同时也是它的串口

## 视频教程（Bilibili）

视频中的「圣诞幸运星」即本项目。

- [组装教程](https://www.bilibili.com/video/BV1a3SAzKEwz/)（3:13）
- [模式切换](https://www.bilibili.com/video/BV1X3SAzKEjd/)（0:45）

## 开源资料

| 内容 | 位置 |
| --- | --- |
| 固件 | [本仓库](https://github.com/KediYan/Christmas-Star-for-Joyce)，见下文「两个程序」 |
| 3D 打印外壳 | [enclosure](enclosure/) 文件夹（4 个 STEP 文件） |
| 原理图和 PCB | [立创开源硬件平台](https://oshwhub.com/eda_rykjdper/project_tklldinu) |

## 材料清单

| 零件 | 数量 | 备注 |
| --- | :---: | --- |
| 圣诞星 PCB | 1 | 150 mm |
| PCB 底座 | 1 | 70 mm 圆形 |
| XIAO ESP32-S3 | 1 | 主控（MCU） |
| 3D 打印外壳 | 4 | 底座壳、顶盖壳、星星夹（前）、星星夹（后） |
| M3 × 20 mm 螺丝 | 7 | 螺丝头直径 ≤ 6 mm、高 ≤ 3 mm |
| M3 螺母 | 7 | 六角 |

## 实物图

| 圣诞星 PCB | PCB 底座 + XIAO ESP32-S3 |
| :---: | :---: |
| ![圣诞星 PCB](images/photo-star-pcb.png) | ![PCB 底座和 XIAO ESP32-S3](images/photo-base-pcb-xiao.png) |
| **3D 打印外壳（白色）** | **7 × M3×20 螺丝 + 7 × M3 螺母** |
| ![3D 打印外壳](images/photo-enclosure.png) | ![螺丝和螺母](images/photo-screws-nuts.png) |

## 3D打印外壳CAD 渲染图

| 星星夹（前） | 星星夹（后） |
| :---: | :---: |
| ![星星夹前](images/Base_Enclosure_v1_Collar_Front.png) | ![星星夹后](images/Base_Enclosure_v1_Collar_Back.png) |
| **底座壳** | **顶盖壳** |
| ![底座壳](images/Base_Enclosure_v1_Cup.png) | ![顶盖壳](images/Base_Enclosure_v1_Lid.png) |

## 两个程序

每个文件夹都是一个独立的 Arduino 程序（sketch）。XIAO 运行的是你最后上传的那一个。

| 程序 | 是什么 | 用途 |
|---|---|---|
| [star_modes](star_modes/) | 星星的固件：7 种灯效，用 XIAO 上的 B 键切换。 | 日常使用。 |
| [Test/star_power_test](Test/star_power_test/) | 分步硬件测试，在串口监视器里操作。 | 检查新焊好的板子。 |

### star_modes 的灯效

模式名称和串口里显示的一致，保留英文。

| # | 模式 | 效果 |
|---|---|---|
| 1 | Fill, gold（填充，金色） | 各圈从中心往外逐一点亮并保持。整颗星亮满后停 2 秒，淡出，然后重新开始。 |
| 2 | Radiate, gold（放射，金色） | 一次亮一圈，每圈渐变过渡到下一圈，从中心圈一直到最外圈。 |
| 3 | Rings, gold（光环，金色） | 和上一个一样，但方向相反：从最外圈到中心。 |
| 4 | Breathe, gold（呼吸，金色） | 整颗星慢慢变亮再变暗，每 6 秒一次。 |
| 5 | Glow, gold（常亮，金色） | 所有灯珠常亮。 |
| 6 | Glow, white（常亮，白色） | 所有灯珠常亮，白色。 |
| 7 | Snow, white（飘雪，白色） | 雪花往下飘，堆在最下面的星角里。堆满后停 5 秒，融化，然后重新下雪。 |

## 需要准备

- 组装好的星星板和底座板，以及一根 USB-C 数据线。
- 日常使用：一个 5 V / 3 A 的 USB-C 充电器。测试时用电脑的 USB 口也能带动星星，但在最亮的时候电压会下降；输出更弱的 USB 口可能带不动。
- Arduino IDE 2.x，并安装：
  - 开发板包 **esp32 by Espressif Systems**，版本 **3.3.10**
  - 库 **FastLED**，版本 **3.10.3**

代码依赖这两个确切版本的细节，升级其中任何一个之前请先确认。

## 上手步骤

1. **插上星星。** 先拔掉 USB，再把星星插进底座中间的两个 3 针插座，**灯珠一面背对 XIAO**。
   - 插反的话，星星会把 5 V 和地短路。底座会限流，固件也会在约 20 ms 内关掉 LED 电源，但不要这样用。
   - 插拔星星之前，一定先拔掉 USB。
2. **上传。** 把 XIAO 连到电脑。在 Arduino IDE 里打开 `star_modes/star_modes.ino`，开发板选 **XIAO_ESP32S3**（选项保持默认），再选 XIAO 的端口，然后点「上传」。
   - 第一次编译要几分钟，因为 FastLED 很大。
   - 如果上传失败或端口消失：按住 BOOT，点一下 RESET，松开 BOOT，再上传一次。
3. **完成。** 之后只要通电，星星就会自己亮起来，接不接电脑都一样，所以可以把它换到充电器上用。

也可以在本文件夹里用命令行：

```sh
arduino-cli compile --fqbn esp32:esp32:XIAO_ESP32S3 star_modes
arduino-cli board list          # 显示 XIAO 的端口，例如 COM5
arduino-cli upload -p COM5 --fqbn esp32:esp32:XIAO_ESP32S3 star_modes
```

做硬件测试时，把 `star_modes` 换成 `Test/star_power_test`。

## 使用方法

- **切换模式：** 按 **B** 键（USB-C 口旁边的 BOOT 键）。模式 7 之后回到模式 1。拔掉电源后，星星会记住当前模式。
- 插 USB 或按 RESET 时不要按住 B。那样 XIAO 会进入上传模式，星星会一直不亮，直到你按 RESET。
- **如果灯珠全灭、XIAO 的用户指示灯常亮：** 说明底座检测到了 LED 电源故障，最可能是星星插反了。LED 电源会一直关着，直到你拔掉 USB 或按 RESET。
- **串口监视器**（可选）：波特率 115200，行尾选「New Line」。
  - `?` 列出所有模式，并显示 USB 电压：当前值和本模式下的最低值。
  - `m <编号>` 跳到指定模式。
  - `x` 关掉灯珠，`go` 重新打开。

## 修改灯效

模式列表在 `star_modes.ino` 靠前的位置，一行一个模式：效果、颜色、时间和名称。增加、删除或调整这些行的顺序，然后重新上传即可。颜色定义在列表上方，效果参数在列表下方。

编译时会做检查：会超过 LED 电流上限的设置无法通过编译；运行时如果某一帧仍会超限，固件会把它按比例调暗。

## 电源与安全

- 固件把灯珠的电流控制在约 1.155 A 以内，低于底座自身的限流值（最低 1.35 A）。没有实测之前，不要调高这个上限。
- 在上限时，整颗星从 USB 取电约 1.2–1.3 A。
- 所有 LED 电流都经过 XIAO 上的一条细走线。接近上限时它的发热还没测过，所以用常亮（Glow）模式跑一段时间后，摸一下 XIAO，确认只是温热。

## 测试新板子（Test/star_power_test）

第一次插 USB 之前：

1. 检查插座引脚和 U1 上有没有连锡。U1 是 XIAO 下面那颗 6 脚小芯片，把 XIAO 从插座上拔下来才能看到。
2. 不插 USB、不插星星，在底座插座、XIAO 的 5V 引脚和星星的排针上量 5V 对 GND，不能短路。读数一开始慢慢上升是正常的，那只是电容在充电。

然后上传 `Test/star_power_test`，打开串口监视器，按顺序输入各步骤。在你开始某一步之前，什么都不会亮。

| 输入 | 步骤 |
|---|---|
| `1` | 不插星星：XIAO 的用户指示灯闪烁，每秒打印一次 USB 电压和故障信号（应为 HIGH）。 |
| `2` | 拔掉 USB，插上星星，重新连上后输入 `2`。LED 电源打开，故障信号必须保持 HIGH。 |
| `3` | 第一颗灯珠依次显示红、绿、蓝。 |
| `4` | 一颗灯珠沿着灯链从 0 走到 149。灯链断开的话，断点之后的灯珠都不亮，记下第一颗不亮的。 |
| `5` | 每一圈单独点亮。各圈应为 54、42、30、18 和 6 颗。 |
| `6` | 所有灯珠亮白色，每输入一次 `n` 亮一级，直到上限。出现故障或 USB 电压低于 4.60 V 时会自动停止；大多数电脑 USB 口在到达最高一级之前就会触发。 |

`n` 进入下一部分或下一步，`x` 关掉灯珠和 LED 电源，`reboot` 重启 XIAO，`?` 显示帮助。串口监视器只用来输入命令，看到的现象请另外记下来。

## 文件说明

| 路径 | 内容 |
|---|---|
| `star_modes/`, `Test/star_power_test/` | 两个程序。每个都有自己的一份 `star_hw.h` / `star_hw.cpp`（每一帧 LED 数据都要经过的安全层）和 `led_map.h`。 |
| `led_map.csv` | 每颗灯珠所在的圈、星角、位置和灯链序号。 |
| `tools/gen_led_map.py` | 检查 `led_map.csv` 并为程序生成 `led_map.h`，例如 `python tools/gen_led_map.py star_modes/led_map.h`。不要手动修改 `led_map.h`。 |
| `enclosure/` | 3D 打印外壳的 4 个 STEP 模型。 |
| `images/` | 本简介用到的照片和渲染图。 |
| `MCU Xiao ESP32/` | XIAO ESP32-S3 的数据手册。 |
| `CLAUDE.md` | 开发笔记（英文）：硬件参数、引脚表、固件安全规则和代码结构。是写给本项目使用的 AI 编程助手 Claude Code 看的，但任何人都能读。 |

新灯效写在 star_modes 里。每一帧都必须经过 `star::sendFrame()`，因为直接调用 `FastLED.show()` 会绕过电流上限。具体规则见 CLAUDE.md。

## 写在最后
 
这颗星，是我在加州一号公路的旅行里送给Joyce的。送星星那天，我们在 La Jolla 看了这一路的第三个日落。
 
这个秋季学期，我在创业做原型机，PCB、硬件、程序样样都要上手。最忙、压力最大的那几个月，是她陪着我过来的。所以我把一学期攒下和积累得经验都放进了这颗星里。

这一路记得住的，都是她在身边的时候。Thank you, and I love you, Joyce。往后的日落，我都想和你一起看。