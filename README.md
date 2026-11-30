# 猫爪打字练习

《猫爪打字练习》是《面向对象程序设计》课程的期末项目。练习模块使用 C++ 和 raylib，面向在 Windows 上练习英文输入的初学者。

## 课程提交与独立验收

本项目自编运行时代码统一使用 **C++17**。练习状态、字符判定、进度和界面由 C++ 实现，使用 raylib 绘制。Windows 窗口与进程管理也使用 C++。PowerShell 用于下载依赖和调用编译器。

课程验收可以只运行练习。此模式只需要 64 位 MinGW-w64 和 raylib，构建时会按需下载 raylib。它使用与完整版本相同的练习逻辑。

```powershell
.\build-windows.ps1
.\build\windows\CatPawTyping.exe --practice-only
```

Clack-Clack 是可选第三方程序，负责提供原版猫、键盘画面与跟随效果。课程展示中应标明这一来源；计时、正确率和重开等后续练习功能由本项目的 C++ 实现。

## 运行带原版猫的 Windows 原型

准备 64 位 MinGW-w64 和 7-Zip，把 `g++.exe` 与 `7z.exe` 加入 `PATH`。如果 Clack-Clack 已在桌面单独运行，请先退出该程序。在项目根目录的 PowerShell 运行：

```powershell
.\build-windows.ps1 -WithClackClack
.\build\windows\CatPawTyping.exe
```

构建脚本按需从官方发布页下载 raylib 5.5 与 Clack-Clack v0.2.35。Clack-Clack 的下载包通过 SHA-256 校验，程序保存在 `build/clack-clack/original`。游戏会启动它，并通过 Windows 的实时窗口预览把原版猫和键盘显示在游戏上方中央。最小化游戏时预览会隐藏，退出游戏也会关闭它。

## 练习与按键反馈

练习句是 `Can cats nap?`。窗口按实际输入的字符判定，区分 `c` 和 `C`、`/` 和 `?`。比如先输入小写 `c`，当前格变红并显示实际输入是小写；输入大写 `C` 后才会继续。空格显示为开口朝上的框 `␣`，题句使用容易分辨的字符。猫和键盘的反馈由实际运行的 Clack-Clack 提供；猫的位置固定在上方，练习进度只更新文字。

- `TypingSession` 保存练习句子，判断用户输入并更新进度。
- `ClackCompanion` 负责启动 Clack-Clack、显示它的原版窗口预览，并在退出时关闭该进程。

## 参考资料

- [raylib 5.5 发布页](https://github.com/raysan5/raylib/releases/tag/5.5) · zlib 许可，构建目录保留 `raylib-LICENSE.txt`。
- [Clack-Clack 官方 Windows 发布页](https://github.com/Chingyim/Clack-Clack/releases/tag/v0.2.35) · 原版程序按需从上游下载，项目仓库保存课程练习和窗口联动代码。
- [金山打字通官网](https://www.51dzt.com/) · 练习设计参考。
