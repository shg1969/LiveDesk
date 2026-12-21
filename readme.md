# LiveDesk

Windows 桌面直播 / 录屏程序。音频由 `waveIn` 采集，视频由 `GDI` 抓取主屏幕；音频编码
支持 `alaw`（G.711a）与 `AAC`，视频编码支持 `H.264`（x264）与 `H.265`（x265）。

支持以下输出方式：

- **avkcp**：基于 KCP 的局域网/低延迟音视频传输，可用 fanplayer 直接打开 `avkcp://`
- **ffrdp**：自定义 ffrdp 协议，支持 FEC、自适应码率，可用 fanplayer 打开 `ffrdp://`
- **RTSP**：基于 live555 的 RTSP 服务器
- **RTMP**：基于 librtmp 的 RTMP 推流
- **AVI / MP4**：屏幕录制并保存为分段文件

当前仓库已从 VS2005 工程迁移为 **VS2022（平台工具集 v143）** 工程，详见下文。

---

## 目录结构

```
LiveDesk/
├─ LiveDesk.sln                VS2022 解决方案（6 个工程）
├─ LiveDesk/                   主程序与采集/编码模块
│   ├─ main.c                  参数解析、模式分发、控制台命令
│   ├─ adev.c/h                waveIn 音频采集
│   ├─ vdev.c/h                GDI 屏幕采集
│   ├─ alawenc.c               alaw 编码
│   ├─ aacenc.c                AAC 编码（libfaac）
│   ├─ h264enc.c / h265enc.c   视频编码（libx264 / libx265）
│   ├─ log.c/h                 日志（OutputDebugString）
│   └─ codec.h                 编解码器统一接口
├─ avkcp/                      avkcp 推流服务端 avkcps + 客户端 avkcpc + KCP 实现
├─ ffrdp/                      ffrdp 推流服务端 ffrdps + 键鼠控制
├─ LibRTSP/                    live555 RTSP 服务器封装
├─ Mp4Recorder/                AVI / MP4 封装与录制
├─ RtmpPusher/                 librtmp 推流
├─ test/                       avkcp 接收验证小工具（test_recv.c / build.bat）
├─ live555/ ffmpeg-win32/ openssl-win32/ pthread-win32/
│  libx264/ libx265/ libfaac/ librtmp/   第三方头文件、静态库与 DLL
├─ readme.txt                  原作者早期说明
└─ readme.md                   本文件
```

---

## 编译（VS2022）

### 环境要求

- Visual Studio 2022，平台工具集 **v143**
- 系统：Windows，**仅支持 32 位（Win32 / x86）配置**（`Debug|Win32`、`Release|Win32`）
- 仓库已自带全部第三方静态库与 DLL，无需额外安装 ffmpeg / live555 / openssl 等

### IDE

打开 `LiveDesk.sln`，切换配置为 `Release|Win32`（或 `Debug|Win32`），执行
**生成 → 重新生成解决方案**。

### 命令行（MSBuild）

```bat
msbuild LiveDesk.sln /p:Configuration=Release /p:Platform=Win32 /t:Rebuild
```

（`msbuild.exe` 在 VS2022 的 `MSBuild\Current\Bin\` 下，也可在 “x64 Native Tools / Developer
Command Prompt” 中直接执行。）

生成结果：

- 可执行文件：`$(SolutionDir)$(Configuration)\LiveDesk.exe`（即 `Release\LiveDesk.exe` / `Debug\LiveDesk.exe`）
- 静态库：`$(SolutionDir)$(Configuration)\*.lib`
- Post-Build 会自动把运行时 DLL 复制到 exe 同目录：
  `pthread-win32\dll`、`openssl-win32\dll`、`ffmpeg-win32\bin`、`libfaac`、`libx264`、
  `libx265`、`librtmp` 下的 `*.dll`

### 迁移相关配置说明（不要随意改回）

| 配置 | 位置 | 原因 |
|---|---|---|
| 运行库统一 `/MD`（`MultiThreadedDLL`） | 6 个工程全部配置 | 预编译的 live555/x264/x265 等库是 release `/MD`，混用 `/MDd` 会报 `LNK4098` / 符号冲突 |
| 链接 `legacy_stdio_definitions.lib` | `LiveDesk.vcxproj` | live555 是旧工具链编译，引用 `__imp__fprintf/sprintf/sscanf` |
| `ImageHasSafeExceptionHandlers=false`（`/SAFESEH:NO`） | `LiveDesk.vcxproj` | 预编译库缺少 SafeSEH 信息，否则 `LNK2026` / `LNK1281` |
| 关闭全程序优化（移除 `WholeProgramOptimization`） | 全部工程 Release | 避免 `/OPT:NOREF` 与 `/LTCG:incremental` 冲突（`LNK1295`） |
| 5 个库工程通过 `ProjectReference` 被 LiveDesk 引用 | `LiveDesk.vcxproj` | 负责链接与生成顺序 |

---

## 运行

请在输出目录（`Release\` 或 `Debug\`）下运行，以保证同目录的 DLL 能被找到：

```bat
cd Release
LiveDesk.exe [参数...]
```

运行环境要求：

- 有可用的 **会话桌面**（GDI 屏幕采集）
- 有可用的 **录音输入设备（waveIn）**；否则 `adev_init` 失败，程序可能异常

不带参数时默认启动 **RTSP 服务器**（流名 `livedesk`，端口固定 554）。

### 命令行参数

输出方式参数（同一时刻只启用一种，若同时给出多个，后出现在命令行上的生效）：

| 参数 | 说明 |
|---|---|
| `--avkcps=<port>` | 启动 avkcp 推流服务器（UDP，监听 `<port>`，默认 8000） |
| `--ffrdps=<port>` | 启动 ffrdp 推流服务器（UDP，监听 `<port>`，默认 8000） |
| `--rtsp=<name>` | 启动 RTSP 服务器，端口固定 554，流名 `<name>` |
| `--rtmp=<url>` | 向 RTMP URL 推流 |
| `--mp4=<name>` | 录屏保存为分段 MP4（`<name>-001.mp4` …） |
| `--avi=<name>` | 录屏保存为分段 AVI（`<name>-001.avi` …） |

编码 / 其它参数：

| 参数 | 说明 | 默认值 |
|---|---|---|
| `--aac` | 音频使用 AAC；不指定则使用 alaw | alaw |
| `--channels=N` | 音频声道数 | 1 |
| `--samplerate=Hz` | 音频采样率 | 8000 |
| `--abitrate=bps` | 音频码率 | alaw 时强制 64000；AAC 默认 16000 |
| `--h265` | 视频使用 H.265；不指定则使用 H.264 | H.264 |
| `--vwidth=W` | 视频宽度（编码分辨率） | 主屏幕宽度 |
| `--vheight=H` | 视频高度（编码分辨率） | 主屏幕高度 |
| `--framerate=N` | 视频帧率 | 20 |
| `--vbitrate=bps` | 视频码率 | 512000 |
| `--duration=ms` | 录像分段时长（毫秒） | 60000 |
| `--ffrdpstxkey=<key>` | ffrdp 发送数据 AES256 key（≤31 字符） | 空 |
| `--ffrdpsrxkey=<key>` | ffrdp 接收数据 AES256 key（≤31 字符） | 空 |

说明：

- 使用 alaw 时（未加 `--aac`），程序会强制 `channels=1 / samplerate=8000 / abitrate=64000`。
- `--vbitrate=auto` 仅在 `--ffrdps` 模式下有效：启用 ffrdp 自适应码率列表
  （250k ~ 2.7M bps）。
- `vdev` 始终抓取整个主屏幕；`--vwidth/--vheight` 只决定编码器的输出分辨率
  （编码前用 swscale 缩放）。
- 录像（`--mp4` / `--avi`）与 RTMP 初始化后自动开始推流/录制，可通过交互命令暂停/恢复。

### 交互命令

程序启动后从标准输入读取命令（以空白分隔，每输入一条回车执行）：

| 命令 | 说明 |
|---|---|
| `help` | 显示帮助 |
| `quit` / `exit` | 退出程序（释放资源后正常退出） |
| `record_start` | 开始/恢复 AVI/MP4 录制（录像模式） |
| `record_pause` | 暂停 AVI/MP4 录制（录像模式） |
| `rtmp_start` | 开始/恢复 RTMP 推流（RTMP 模式） |
| `rtmp_pause` | 暂停 RTMP 推流（RTMP 模式） |
| `ffrdps_dump <val>` | ffrdp 调试转储（ffrdp 模式） |
| `ffrdps_adaptive_bitrate_en <val>` | 开关 ffrdp 自适应码率（ffrdp 模式） |
| `ffrdps_reconfig_bitrate <val>` | 动态调整 ffrdp 码率（ffrdp 模式） |

> `readme.txt` 中提到的 `mp4_start` / `mp4_pause` / `ffrdps_dump` 等旧命令名与当前
> `main.c` 不一致，以本节为准。

---

## 各输出模式用法示例

以下示例均假设当前目录为 `Release\`，并先按需修改参数。

### 1. avkcp 推流（重点）

```bat
:: 最简：alaw 8k 单声道 + 屏幕采集
LiveDesk.exe --avkcps=8000 --framerate=10 --vbitrate=800000

:: 带 AAC 立体声、限制编码分辨率
LiveDesk.exe --avkcps=8000 --aac --channels=2 --samplerate=48000 --abitrate=128000 ^
             --vwidth=1280 --vheight=720 --framerate=15 --vbitrate=1500000
```

- 服务端在 **UDP 8000** 上监听，等待客户端先发包建立连接（fanplayer 侧 `avkcpc` 每秒发 `"hb"` 心跳）。
- 客户端用 fanplayer 打开：`avkcp://<服务器IP>:8000`（也可用 `testplayer` 的 打开 URL 功能）。
- **单客户端**：`avkcps` 只记录一个客户端地址，同一时刻只能服务一个客户端。
- 客户端超过 **3 秒** 没有心跳会被服务端断开；断开后会停止采集与编码，等待下次连接。
- 状态日志（stdout）：
  - `===ck=== client connected !`
  - `ikcp_waitsnd: <n>`
  - `===ck=== client disconnect, no heart beat !`
- 帧格式（应用层，4 字节头 + payload，小端）：
  `uint32 typelen = (len << 8) | type`，`type ∈ {'I','A','V','T'}`
  - `'I'`：会话参数文本（`aenc` / `channels` / `samprate` / `venc` / `width` / `height` /
    `frate` / `vps` / `sps` / `pps`，vps/sps/pps 为十六进制串）
  - `'T'`：时间戳（毫秒，占高 24 位）
  - `'A'` / `'V'`：裸音频 / 视频编码帧

### 2. RTSP 服务器

```bat
LiveDesk.exe --rtsp=live --framerate=20 --vbitrate=1000000
```

- 端口固定 **554**（live555 代码中写死，需确保端口空闲且具备相应权限）
- 播放地址：`rtsp://<服务器IP>:554/live`

### 3. RTMP 推流

```bat
LiveDesk.exe --rtmp=rtmp://192.168.1.10:1935/live/stream ^
             --aac --channels=2 --samplerate=44100 --abitrate=128000 ^
             --framerate=25 --vbitrate=2000000
```

### 4. 录屏为 MP4 / AVI

```bat
:: 每 60 秒切一个文件：rec-001.mp4、rec-002.mp4 ...
LiveDesk.exe --mp4=rec --duration=60000 --aac --channels=2 --samplerate=48000 ^
             --framerate=25 --vbitrate=1500000
```

- 初始化后自动开始录制；可用 `record_pause` / `record_start` 控制。
- AVI 模式使用 `--avi=rec`（音频为 alaw）。

### 5. ffrdp 推流

```bat
LiveDesk.exe --ffrdps=8000 --ffrdpstxkey=0123456789abcdef ^
             --ffrdpsrxkey=0123456789abcdef --vbitrate=auto --framerate=20
```

- 客户端 fanplayer 打开 `ffrdp://<服务器IP>:8000`，并配置相同的收发 key。
- 动态调试命令：`ffrdps_dump <val>`、`ffrdps_adaptive_bitrate_en <0|1>`、
  `ffrdps_reconfig_bitrate <bps>`。

---

## avkcp 推流验证工具（`test/`）

`test/test_recv.c` 是一个最小的接收端验证程序，直接调用 `player-windows\x64\Release`
下的 `fanplayer.lib / fanplayer.dll` 的公开 API：

- 创建一个 Win32 窗口
- `player_open("avkcp://127.0.0.1:8000", hwnd, &params)`
- 收到 `MSG_OPEN_DONE` 后调用 `player_play`
- 每秒打印解析出的视频分辨率、实时码率、播放位置
- 等待约 3.5 秒后调用 `player_snapshot` 保存截图（验证解码/渲染真实有效）

### 编译

`test/build.bat` 会用 VS2022 x64 工具链编译（假定 LiveDesk 位于 fanplayer-master 下）：

```bat
test\build.bat
```

它依赖：

- 头文件：`..\..\src`（fanplayer 的 `ffplayer.h` 等）
- 导入库：`..\..\player-windows\x64\Release\fanplayer.lib`
- 运行时 DLL：`player-windows\x64\Release` 下的 `fanplayer.dll`、`avkcpdemuxer.dll`、ffmpeg 等

### 使用

```bat
cd test
set PATH=..\..\player-windows\x64\Release;%PATH%
test_recv.exe avkcp://127.0.0.1:8000 snap.jpg 8000
```

参数：`test_recv.exe <avkcp-url> <截图文件> <等待毫秒>`（后两项可省略，默认
`snap.jpg`、`8000`）。

成功时会看到类似输出：

```
player_open -> 000002E1BBF38BB0
MSG_FANPLAYER id=0x4F50454E (OPEN) t=0
player_play called
t=1313 open=1 played=1 vw=1920 vh=1080 datarate=89865 pos=...
player_snapshot(snap.jpg) ret=0
closed. open=1 fail=0
```

> `stderr` 中的 `fopen ... yolo-fastest-1.1_body.param failed` 是 `ffobjdet`
> 目标检测模型缺失提示，和 avkcp 推流/播放无关，可忽略。

端到端自测流程：

```bat
:: 终端 1：起推流服务端
cd Release
LiveDesk.exe --avkcps=8000 --framerate=10 --vbitrate=800000

:: 终端 2：启动接收验证
cd test
set PATH=..\..\player-windows\x64\Release;%PATH%
test_recv.exe avkcp://127.0.0.1:8000 snap.jpg 8000
```

> 注意：`player-windows\testplayer\testplayer.exe` 的源码把播放地址写死成了
> `rtsp://192.168.2.101:6887/live`（命令行参数分支被 `#if 0` 关闭），直接运行它无法
> 打开本文档的 avkcp 地址，验证请使用 `test_recv.exe` 或自行用 fanplayer API 打开。

---

## 常见问题

- **编译成功但有 `MSB4211`、`D9035 Gm`、`LNK4098` 等警告**：VS2022 对旧工程升级的提示，
  不影响生成和运行。
- **`LNK4217 / LNK4286: ___iob_func` 警告**：`LibRTSP/RtspServer.cpp` 中为旧版 live555
  保留的 `__iob_func` 兼容定义与 live555 预编译库冲突导致，仅是警告；如需静默，可在
  `LiveDesk.vcxproj` 的 `<Link>` 中加入
  `<AdditionalOptions>/IGNORE:4217,4286 %(AdditionalOptions)</AdditionalOptions>`。
- **`You must include stdint.h or inttypes.h before x264.h`**：x264 头文件的编译提示消息，
  不影响运行。
- **运行提示 `failed to open wavein device !` 或无声音/崩溃**：当前系统没有 waveIn
  录音输入设备，音频采集初始化失败；请先确保存在可用录音设备。
- **avkcp 连接不上**：确认服务端与客户端在同一网段、防火墙放行 UDP 8000；
  确认客户端 URL 格式为 `avkcp://<IP>:<port>`。
- **avkcp 第二个客户端连不上**：`avkcps` 为单客户端设计，断开第一个后再连。
- **端口冲突**：`--avkcps` 与 `--ffrdps` 默认都使用 8000（同一进程只会启用一种模式，
  不会同时绑定）；RTSP 固定 554。
- **无法在无桌面会话运行**：依赖 GDI 抓屏，需要交互式桌面会话。
