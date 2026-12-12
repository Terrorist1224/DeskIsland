# 桌屿 DeskIsland 原生版

DeskIsland 是 Windows x64 桌面磁贴工具，提供桌面搜索、待办、多媒体设备选择和倒计时。原生版使用 C++20、Win32 和 Direct2D，推荐 Windows 11 22H2 或更新系统。

## 安装与升级

1. 运行 `DeskIsland-1.0.1-Setup.exe`，选择当前账号可写的独立目录。安装程序使用中文界面，按当前用户安装。
2. 安装器会创建开始菜单快捷方式。首次安装默认勾选“创建桌面快捷方式”，可以取消。安装后从开始菜单或桌面打开“桌屿 DeskIsland”。
3. 若要登录后进入托盘，在设置中开启“登录 Windows 时自动启动”。Windows 使用当前用户的 `DeskIslandNative` 启动项。若系统禁用了该项，还需在 Windows 的“应用 → 启动”中允许。

升级原生版前，从托盘退出程序，再运行新安装包。升级沿用原目录，保留 `data/`。卸载会移除安装器创建的快捷方式和指向该安装路径的登录启动项，保留个人数据。

原生版从 1.0.0 独立编号。旧版 Electron 1.6.4 的用户请先备份 `data/deskisland.json`，再安装到单独目录。旧版卸载器会删除其 `data/`。旧版的天气、便签、翻译及其他未移植功能请在迁移前另存数据。

## 使用

- 默认开启桌面搜索、待办、多媒体和倒计时。点击主控侧栏名称看预览，用右侧开关控制显示。关闭主控后磁贴继续运行，单击托盘图标重新打开，右键退出。
- 选择“编辑桌面”后拖动磁贴，右下角缩放，按 Esc 结束。按显示器工作区吸附到 16 DIP 网格。待办、多媒体、倒计时默认及最小高度均为 160 DIP。待办可独立调整宽高，多媒体和倒计时可横向或纵向拖动，保持原比例。
- 主控和磁贴使用深色半透明圆角。系统支持时会模糊背后的内容，否则保留透明度和圆角。
- 搜索框默认使用最小尺寸 240 × 48 DIP，与待办默认同宽。搜索只读个人和公共桌面的第一层。单击打开，Esc 或失焦收起。快捷方式按桌面名称搜索。
- 待办右下角加号新增，闹钟按钮选择日期与时分秒。拖动排序，单击后确认完成。程序未运行、磁贴关闭、锁屏、休眠时错过的待办不补弹。
- 多媒体选择系统输入和输出。手动切换会更改该方向的系统和通信默认设备。不存在录音和音量功能。
- 倒计时可通过滚轮、点击相邻数字或上下拖动调节，右上角管理预设。滚轮下滑选下一项，上滑选上一项。开启 Windows 动画效果时，数字会跳动回弹，圆环在到点前收缩淡出。关闭全屏提醒后点勾号复位。休眠计入时长，退出或关闭该磁贴会取消计时。

## 数据与迁移

首次保存后，配置位于程序目录的 `data/deskisland.json`。保存时先写入同卷的 `.tmp/save/`，再原子替换配置。开发版使用项目根目录下的 `data/`，不提供新建登录启动项的入口。

- **从 Electron 导入**。在“设置 → 选择配置文件”中选取已备份的 `deskisland.json`，核对摘要后确认。只导入四种受支持磁贴的配置，替换现有布局和内容，并停止当前计时。成功后关闭一次性导入入口。
- **迁移原生版**。退出托盘，备份目标目录已有数据，再复制整个 `data/`。换电脑后如需登录启动，请在新电脑重新开启。
- **恢复配置**。导入覆盖已有配置或调整旧版默认布局前，会在 `data/` 留下 `deskisland.json.{GUID}.bak`。退出程序并保留当前文件后，将所需备份的副本改名为 `deskisland.json`。程序不会自动覆盖损坏的配置。

## 开发

需要 Visual Studio 2022 C++ x64 工具链、Windows SDK 和 CMake 3.22 以上版本。Micula 头文件随源码提供。双击 `start.cmd` 可构建并启动。构建时，`assets/icon.ps1` 将原项目图标封装成 ICO，供主程序、托盘和安装器共用。

项目临时文件和中间产物集中在 `.tmp/`。关闭正在使用该目录的开发程序和工具后，可删除整个目录。`start.cmd` 会重新配置并构建。`data/` 和 `dist/` 分别保留用户数据和正式交付物。

- `start.cmd --build-only` 只生成 Release 主程序。运行文件位于 `.tmp/build/Release/DeskIsland.exe`，按这个相对位置解析项目数据目录。
- 在 VS 2022 开发者 PowerShell 中依次运行以下命令，构建主程序和测试工具。

```powershell
cmake --preset native
cmake --build .tmp/build --config Release --parallel
ctest --test-dir .tmp/build -C Release --output-on-failure
cmake --build .tmp/build --config Debug --parallel
ctest --test-dir .tmp/build -C Debug --output-on-failure
```

## 生成安装包

安装 Inno Setup 7 后，在项目根目录用 PowerShell 运行 `./installer/package.ps1`。脚本调用 `start.cmd --build-only`，根据 `CMakeLists.txt` 的项目版本生成 Windows x64 安装包。暂存文件位于 `.tmp/packaging/`，最终的 `DeskIsland-X.Y.Z-Setup.exe` 和 `.sha256` 位于 `dist/`。脚本不会覆盖同版本成品，也不会打包开发配置或缓存。

[更新日志](CHANGELOG.md) · [工程与验证](docs/ENGINEERING.md) · [性能记录](docs/PERFORMANCE.md) · [第三方声明](THIRD_PARTY_NOTICES.md) · [Electron 版源码](https://github.com/Terrorist1224/DeskIsland/tree/163aa1b064c1e220375df066536ac82c16f9d225)
