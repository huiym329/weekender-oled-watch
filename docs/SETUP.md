# 接线、配置与烧录

## 准备

准备项目现有XIAO ESP32-C3、OLED和USB-C数据线；确认OLED供电规格与驱动芯片。
当前程序按SSD1306、128×64、I²C编写，具体商品型号待核对。

| OLED引脚 | XIAO |
| --- | --- |
| GND | GND |
| VCC/VDD | 确认模块支持3.3V后接3V3 |
| SDA | D4 / GPIO6 |
| SCL/SCK | D5 / GPIO7 |

保持已验证的原接线。接线前断电，按名称核对而不是按线色。

## 安装软件

1. 安装 [Arduino IDE](https://www.arduino.cc/en/software)。
2. 文件→首选项，在附加开发板管理器网址添加：
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`。
3. 开发板管理器搜索`esp32`，安装Espressif Systems提供的支持包。
4. 库管理器搜索`U8g2`，安装oliver/olikraus提供的库。
5. `WiFi.h`、`Wire.h`、`time.h`随ESP32环境提供，不另装同名库。

## 配置热点

1. 打开 `firmware/OLED_Clock/`。
2. 复制 `wifi_config.example.h`，将副本改名为 `wifi_config.h`。
3. 在副本里填写热点名称和密码，保留英文双引号及分号。

```cpp
#pragma once
const char* WIFI_SSID = "YOUR_WIFI_NAME";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
```

使用可上网的2.4GHz网络。校园网页认证或企业账号网络不在本版基础配置范围内。
如使用iPhone热点，可开启“最大兼容性”；具体选项以手机系统为准。
大小写、空格和中文名称需完全一致；初次排查可用简单英文数字热点。
保持手机热点开启，检查主板配套天线连接情况。

主程序会优先读取本地 `wifi_config.h`，没有它则读取示例文件。
不要把真实配置写进示例文件后再上传到GitHub。

## 上传

1. 打开 `OLED_Clock.ino`，工程文件夹与主程序同名。
2. 选择开发板 `XIAO_ESP32C3` 和连接后出现的COM端口。
3. 若有`USB CDC On Boot`选项，设为Enabled，便于查看日志。
4. 点✓验证，再点→上传。
5. 上传完成后等待校时，必要时按RESET。之后五页自动轮播。

若找不到端口，先检查是否用了仅供电的数据线。
必要时按住BOOT插USB，松开后重新选端口上传，上传完成后按RESET。

## 联网排查

串口监视器选择115200波特率。

| 提示 | 含义 |
| --- | --- |
| `Set WIFI_SSID` | 示例名称未修改，检查本地配置文件 |
| `Connecting Wi-Fi...` | 尚未连接并取得网络地址 |
| `AP CH... ...dBm` | 启动时扫描到目标热点，显示频道和信号强度 |
| `AP not seen (2.4G)` | 启动扫描未找到同名热点 |
| `WiFi reason: 202` | 认证失败，不单凭此码认定密码必然错误 |
| `WiFi reason: 203` | 关联失败 |
| `WiFi reason: 205` | 连接失败，需要结合上下文判断 |
| `Wi-Fi OK. NTP wait` | 网络就绪，尚未取得NTP时间 |
| `Clock ready` | 已获得真实时间，开始轮播 |

扫描只在启动时执行一次，热点重新开启后可按RESET重新扫描。
收到失败事件后按间隔重试，不会在正常关联或获取IP时反复打断连接。
若已连Wi-Fi但取不到时间，检查互联网可用性，必要时换网络验证。

## 修改页面

`PAGE_DURATION_MS`的五个值依次对应数字、指针、日期、今日进度、距离周末，单位毫秒。
文字在`drawDayProgress`、`drawWeekend`中修改，优先选择短句，避免超出128像素宽度。
修改后重新编译、上传才会生效。

## 检查结果

对照手机北京时间；等待46秒看完整轮播；校时成功后短暂断网检查走时；恢复网络检查重连。
完全断电后需重新联网校时。热点认证问题与NTP时间问题应分开判断。
