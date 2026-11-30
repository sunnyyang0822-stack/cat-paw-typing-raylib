# 猫爪打字练习

《猫爪打字练习》是《面向对象程序设计》课程的期末项目。它是一款面向初学者的 Windows 桌面 2D 英文打字练习游戏，使用 C++ 和 raylib 开发。

## 桌宠交互参考

Clack-Clack 的独立 Windows 程序展示了桌宠如何跟随键盘、鼠标以及切换角色。其 GitHub 仓库发布了应用和演示。课程项目以其中的交互行为为参考，代码与角色画面使用原创实现。[Clack-Clack 官方仓库](https://github.com/Chingyim/Clack-Clack)

## 运行课程原型

在 Windows 上安装 64 位 MinGW-w64，并确认 `g++.exe` 已加入 `PATH`。在项目根目录打开 PowerShell，运行以下命令。构建脚本会在需要时从官方发布页下载 raylib 5.5，首次下载需要联网。

```powershell
.\build-windows.ps1
.\build\windows\CatPawTyping.exe
```

也可以双击 `build/windows/CatPawTyping.exe`。切换到英文输入后，窗口内先输入 `x`，应看到 `a` 的提示变红，小猫停在原位。接着输入 `a`，小猫在上方迈一步，进度变成 `1 / 11`，进入空格位置。输入完整句子 `a cat naps.`，窗口会显示完成提示。窗口有焦点时，画面中的键盘会亮起对应键位，小猫会伸爪回应。鼠标在窗口内移动时，小猫的视线会跟随。

## 玩法

玩家照着屏幕输入一句英文短句。每打对一个字符，小猫就沿键盘上方迈一步。打错时，当前字符高亮，练习停在这一位置，直到玩家输对。后续计划在句子完成时播放伸懒腰动画，并加入用时、正确率和再练一轮的结算页。

画面采用原创的复古卡通练习场景，以奶油色为主，搭配暖橘和墨绿。练习设计参考金山打字通的渐进练习与成绩反馈。

## 面向对象设计

- `TypingSession` 管理练习句子、输入判定和进度，后续会加入计时和统计。
- `Cat` 管理小猫的位置、绘制和迈步，后续会加入待机和庆祝动作。

每收到一个字符，游戏会把它交给 `TypingSession` 判定。字符正确时，游戏通知 `Cat` 迈步。

## 两周计划

- 第一周在 Windows 上编译并打开游戏窗口，跑通输入、反馈、结算和重开。
- 第二周完善练习画面和小猫动作，进行测试，整理运行截图和课程展示 PPT。

## 参考资料

- [raylib 官网](https://www.raylib.com/)
- [raylib 5.5 发布页](https://github.com/raysan5/raylib/releases/tag/5.5) · zlib 许可，构建产物中的 `raylib-LICENSE.txt` 随程序分发。
- [Clack-Clack 官方发布页](https://github.com/Chingyim/Clack-Clack/releases)
- [金山打字通官网](https://www.51dzt.com/)
