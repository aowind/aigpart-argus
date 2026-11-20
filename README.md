# Aigpart Argus

![Aigpart Argus 进程页](docs/screenshot.png)

Aigpart Argus 是一个面向 [Omarchy](https://omarchy.org) 的原生任务管理器：Qt Quick 单窗口、键盘优先、跟随桌面主题与语言。界面与功能参照 Windows 上的 [Ray-lea/Argus](https://github.com/Ray-lea/Argus)，数据采集与系统操作则重新针对 Linux 实现。

截图取自开发机，隐藏了系统进程和详细信息面板，不包含用户名、命令行或文件路径。

## 功能

- **进程**：按应用、进程树、列表三种视图；应用按可执行文件合并，进程树显示父子关系；搜索、排序、折叠分组、隐藏系统进程；右侧详细信息面板显示 CPU / 内存曲线、命令行、优先级、线程数与文件位置。
- **进程操作**：结束进程、结束进程树、设置 nice 优先级、效率模式（nice 19 + `ionice` 空闲类）、暂停 / 恢复（`SIGSTOP` / `SIGCONT`）、添加规则让程序每次启动自动套用、打开文件位置、复制 PID / 路径。
- **概况带**：CPU、内存、最忙的磁盘、网络与 GPU 大号读数，曲线铺满卡片，单击跳到性能页对应设备。
- **性能**：CPU 整体与每核心视图、频率、温度、功耗（有传感器时）、负载；内存组成；每块磁盘读写与活动时间；每个网络适配器；GPU 利用率、温度、显存 / GTT。
- **服务**：列出 systemd 服务，按运行状态筛选，启动、停止、重启、启用、禁用。特权操作交给 polkit。
- **启动**：列出 `/etc/xdg/autostart` 与 `~/.config/autostart`，可启用 / 禁用；系统项通过用户覆盖修改，原文件不动。
- **连接**：`ss` 的 TCP / UDP 端点与所属进程，按状态、协议、端口 / 地址 / 进程筛选，可断开 TCP 连接或结束所属进程。
- **历史**：每 5 秒一帧，保留 7 天；1 小时 / 6 小时 / 1 天 / 7 天，CPU / 内存 / 磁盘 / 网络 / GPU；单击图表任意时刻查看当时最忙的进程。
- **文件占用**：把文件或文件夹拖进窗口，或从门户文件选择器选取，列出正在使用它（句柄、工作目录、映射文件）的进程，可直接结束。
- **运行新任务**：`Ctrl+N` 输入命令，可选以管理员权限（`pkexec`）运行。
- **跟随桌面**：强调色、窗口圆角、深浅色与语言实时跟随 Omarchy；界面提供完整简体中文翻译。
- **常驻**：单实例。`aigpart-argus --toggle` 显示或隐藏窗口，适合绑定到 Hyprland 快捷键。
- **状态栏集成**：双击 Omarchy 状态栏上的系统监控数据（`aowind.sysmon`）即可打开或隐藏 Aigpart Argus；组件调用 `/usr/bin/aigpart-argus --toggle`。

## 与 Windows 版 Argus 的差异

Linux 的桌面与系统接口不同，以下能力按平台重新实现或有明确边界：

| Windows 版 Argus | 本应用 |
| --- | --- |
| 托盘图标、全局快捷键 | Wayland 下 Omarchy 没有托盘。使用 `aigpart-argus --toggle`，自行在 Hyprland 中绑定（应用不会修改你的配置） |
| 服务（Windows SCM） | systemd 服务；`systemctl` 操作经 polkit 授权 |
| 启动项（注册表 / 启动文件夹） | XDG autostart；系统项以用户覆盖禁用 |
| 连接与端口 | `ss`；断开 TCP 需要 root。普通权限下只能看到本用户套接字的进程归属，其他连接仍显示端口 |
| 文件占用 | 只读遍历 `/proc/<pid>/fd`、`cwd`、`exe`、`maps` |
| 替换系统任务管理器、应用内更新 | 不适用，未提供 |
| 每进程网络 / GPU 列 | 未提供；网络与 GPU 总量见性能页 |
| 48 个可选列、列宽拖拽、按用户分组 | 未提供；进程表固定显示名称、CPU、内存、磁盘，其余信息在详情面板 |
| 磁盘 SMART、传感器详情、显卡引擎分图 | 未提供；性能页显示基本信息与总量 |
| 删除服务 / 启动项、备注与置顶 | 不提供，避免破坏系统；启动项可禁用 |
| 管理员模式 | 标准权限可结束自己的进程；系统进程与部分优先级修改需要以 root 运行。`systemctl` 通过 polkit 在图形界面中授权 |

## 构建与运行

需要 Qt 6（`qt6-base`、`qt6-declarative`、`qt6-wayland`、`qt6-svg`）、`qmake6`、`make`、C++ 编译器、`systemd` 与 `iproute2`。Omarchy 默认已具备这些依赖。

```sh
cd ~/Work/aigpart-argus
bin/build
./build/aigpart-argus
```

运行测试（Qt Test，offscreen）：

```sh
bin/test
```

安装为系统应用（生成并安装 `aigpart-argus` 包、`.desktop` 与图标，之后可从 `Super + Space` 启动）：

```sh
bin/install
```

## 快捷键

| 快捷键 | 操作 |
| --- | --- |
| `Ctrl+1` … `Ctrl+6` | 进程、性能、服务、启动、连接、历史 |
| `Ctrl+7` / `Ctrl+8` | 设置 / 关于 |
| `Ctrl+F` 或 `/` | 搜索当前页面 |
| `Ctrl+N` | 运行新任务 |
| `Ctrl+R` | 立即刷新 |
| `↑` / `↓` | 选择行 |
| `←` / `→` | 折叠 / 展开分组或进程树 |
| `Enter` / `Space` | 查看详情或展开所选行 |
| `Delete` / `Alt+E` | 结束所选进程；`Shift+Delete` 跳过确认 |
| `?` | 快捷键与数据来源 |
| `Q`（列表未聚焦时）/ `Ctrl+Q` | 退出；进程列表聚焦时直接输入字母会开始搜索 |
| `Esc` | 关闭对话框或清除搜索 |

全局显示 / 隐藏窗口：`aigpart-argus --toggle`。例如在 Hyprland 配置中加入：

```conf
bindd = CTRL ALT, Escape, Task manager, exec, aigpart-argus --toggle
```

## 数据来源

| 数据 | 来源 |
| --- | --- |
| CPU 使用率、频率 | `/proc/stat`、`/sys/devices/system/cpu/*/cpufreq/scaling_cur_freq` |
| 进程 CPU / 内存 / 线程 / 状态 | `/proc/<pid>/stat`、`/proc/<pid>/io`、`/proc/<pid>/status` |
| 温度、功耗 | `/sys/class/hwmon`（k10temp / coretemp / fam15h_power） |
| 内存组成 | `/proc/meminfo` |
| 磁盘吞吐与活动时间 | `/proc/diskstats`、`/sys/block` |
| 网络吞吐 | `/proc/net/dev`；地址来自 `QNetworkInterface` |
| GPU | `/sys/class/drm/card*/device/gpu_busy_percent`、`mem_info_vram_*`、`mem_info_gtt_*`、hwmon |
| 服务 | `systemctl list-units` / `list-unit-files` |
| 启动项 | `/etc/xdg/autostart`、`~/.config/autostart` |
| 连接 | `ss -H -tunap` |
| 文件占用 | 只读遍历 `/proc/<pid>/{fd,cwd,exe,maps}` |
| 系统负载、运行时间、句柄 | `/proc/loadavg`、`/proc/uptime`、`/proc/sys/fs/file-nr` |

CPU 百分比按整机归一化：所有核心满载为 100%，与 Windows 任务管理器和 Argus 的口径一致。

## 配置与状态

| 路径 | 内容 |
| --- | --- |
| `~/.config/aigpart-argus/aigpart-argus.conf` | 刷新间隔、视图、排序、面板状态、单位等界面偏好 |
| `~/.config/aigpart-argus/rules.json` | 自动套用的优先级 / 效率模式规则 |
| `~/.local/state/aigpart-argus/history/history.db` | 7 天历史（SQLite，WAL） |
| `~/.config/autostart/aigpart-argus.desktop` | “登录时启动”开关创建的文件 |

## 诊断命令

不需要显示服务器时，可以读取一份采样快照或生成截图，便于排查：

```sh
QT_QPA_PLATFORM=offscreen aigpart-argus --dump
QT_QPA_PLATFORM=offscreen aigpart-argus --screenshot /tmp/aigpart-argus.png --page 0 --view applications
```

`--dump` 输出 JSON（指标与前 24 行进程），`--page` 取 0–7，`--view` 取 `applications`、`tree`、`list`。

## 测试

`bin/test` 覆盖：

- `/proc/stat`、`/proc/<pid>/stat`、`meminfo`、`diskstats`、`net/dev` 与 `ss` 输出解析；
- 历史数据库写入、按时间范围聚合、时刻进程查询与清空；
- 文件占用扫描能找到当前测试进程打开的临时文件；
- Omarchy 主题色读取；
- 语言文件与 JSON 翻译目录加载。

## 发布

仓库带有 `bin/publish`。首次发布前先完成 GitHub 登录：

```sh
gh auth login
cd ~/Work/aigpart-argus
bin/publish
```

脚本会创建公开仓库 `aigpart-argus`、推送 `main` 与 `v1.0.0`，构建 Arch 包并发布 Release。可用 `GITHUB_OWNER`、`GITHUB_REPO` 覆盖默认的账号和仓库名。

## 许可与致谢

MIT。界面设计参照 [Ray-lea/Argus](https://github.com/Ray-lea/Argus)（Windows 版，AGPL-3.0-or-later）；本项目未使用其代码。主题跟随与翻译加载沿用 [Omacut](https://github.com/omacom-io/omacut)（MIT）的做法。
