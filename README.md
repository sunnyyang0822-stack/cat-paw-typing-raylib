# 猫爪打字练习

《猫爪打字练习》是《面向对象程序设计》课程的期末项目。练习模块使用 C++ 和 raylib，面向在 Windows 上练习中英文输入的初学者。

## 课程提交与独立验收

本项目自编运行时代码统一使用 **C++17**。练习状态、字符判定、进度和界面由 C++ 实现，使用 raylib 绘制。Windows 窗口与进程管理也使用 C++。PowerShell 用于下载依赖和调用编译器。

课程验收可以只运行练习。此模式只需要 64 位 MinGW-w64 和 raylib，构建时会按需下载 raylib。它使用与完整版本相同的练习逻辑。

```powershell
.\build-windows.ps1
.\build\windows\CatPawTyping.exe --practice-only
```

Clack-Clack 是可选第三方程序，负责提供原版猫、键盘画面与跟随效果。课程展示中应标明这一来源。计时、正确率和重开由本项目的 C++ 实现。

## 运行带原版猫的 Windows 原型

准备 PowerShell 7、64 位 MinGW-w64 和 7-Zip，把 `g++.exe` 与 `7z.exe` 加入 `PATH`。如果 Clack-Clack 已在桌面单独运行，请先退出该程序。在项目根目录的 PowerShell 7 运行：

```powershell
.\build-windows.ps1 -WithClackClack
.\build\windows\CatPawTyping.exe
```

构建脚本按需从官方发布页下载 raylib 5.5 与 Clack-Clack v0.2.35。Clack-Clack 的下载包通过 SHA-256 校验，程序保存在 `build/clack-clack/original`。游戏会启动它，并通过 Windows 的实时窗口预览把原版猫和键盘显示在游戏上方中央。最小化游戏时预览会隐藏，退出游戏也会关闭它。

## 练习与按键反馈

从主界面选择中文或英文练习，点「返回主界面」可切换模式。中文题句是「你好，小猫。」。在 Windows 中文输入法中选定候选词后，已提交的文字逐字进入练习。如果 Windows 让所有窗口共用输入法，可用 Win+Space 切换。Windows 为每个应用窗口单独管理输入法时，游戏会尝试在自己的窗口里选择已安装的中文输入法。

英文题句是 `Can cats nap?`。窗口按实际输入的字符判定，区分 `c` 和 `C`、`/` 和 `?`。空格显示为开口朝上的框 `␣`。两种练习共用计时和结算。首次有效提交开始计时，输对最后一个字符时停止。Backspace 清除错误提示，之前的错键仍计入成绩。结算后按 Enter 可再练同一句。

游戏内「设置 → 外观与动效」可以选择黑猫、暹罗猫或橘白虎斑「黄粽子」，也可以调整交换动画、对峙配音和减少动态效果。游戏使用 Windows UI Automation 把这些操作交给正在运行的 Clack-Clack，原版负责播放交接并保存设置。独立练习模式可使用中英文练习。界面优先使用本机的快乐星球体，也可使用 Windows 的等线或黑体。

「键鼠与隐私」提供按键气泡、键帽刻字、暂停键鼠同步和隐私模式。「声音」提供键盘声开关、音色、音量及试听。带 Clack-Clack 的构建会在本地提取并校验原版 MX Clear 和 MX Blue 键盘录音，练习按键由 C++ 和 raylib 播放。独立练习可复用已提取的录音，音效偏好保存在本机用户目录。

- `TypingSession` 保存练习句子，管理字符判定、进度、计时、统计和重置。
- `WindowsInput` 定位系统输入法的候选窗，保护输入法使用的控制键。已提交字符统一由 raylib 读取。
- `ClackCompanion` 负责启动 Clack-Clack、显示它的原版窗口预览，并在退出时关闭该进程。

## 参考资料

- [raylib 5.5 发布页](https://github.com/raysan5/raylib/releases/tag/5.5) · zlib 许可，构建目录保留 `raylib-LICENSE.txt`。
- [Clack-Clack 官方 Windows 发布页](https://github.com/Chingyim/Clack-Clack/releases/tag/v0.2.35) · 原版程序按需从上游下载，项目仓库保存课程练习和窗口联动代码。
- [金山打字通官网](https://www.51dzt.com/) · 练习设计参考。
