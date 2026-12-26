# HoloBox 赛博鱼缸

HoloBox 是一个基于 ESP32-S3 的桌面虚拟鱼缸项目，计划把游鱼、投喂、时钟、专注计时和室内温湿度放在一块小彩屏上。

## 当前进度

目前是硬件验证版。固件通过 SPI 驱动 ST7789 彩屏，循环切换底色并绘制测试文字，板载 LED 随循环闪烁。鱼缸动画、投喂、时钟、专注计时、温湿度和夜间模式属于后续开发内容。

## 硬件与环境

- 正点原子 ESP32-S3 开发板，工程配置为 16 MiB Flash。
- 当前屏幕配置为 2.4 英寸 ST7789 SPI 彩屏，横屏分辨率为 320 × 240。
- 已验证的开发环境是 ESP-IDF 5.3.4。Windows 下请把工程放在无中文字符的路径，例如 `E:\ESP32Projects\HoloBox`，以避免 Kconfig 读取路径失败。

## 编译与烧录

在已加载 ESP-IDF 环境的终端打开本目录，执行以下命令。烧录时把 `COMx` 换成开发板实际使用的串口号。

```powershell
idf.py build
idf.py -p COMx flash monitor
```

工程入口在 [main/main.c](main/main.c)，硬件相关驱动见 [BSP 说明](components/BSP/README.md)，第三方依赖见 [中间件说明](components/Middlewares/README.md)。板级驱动基于正点原子例程，来源信息保留在相关源码文件中。
