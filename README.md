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

构建脚本按需从官方发布页下载 raylib 5.5 与 Clack-Clack v0.2.35。Clack-Clack 的下载包通过 SHA-256 校验，程序保存在 `build/clack-clack/original`。游戏会启动它，并通过 Windows 的实时窗口预览把原版猫和键盘显示在游戏上方中央。最小化游戏时桌宠和预览一起隐藏。游戏退出时，Windows 会清理本次启动的 Clack-Clack 及其子进程。

## 练习与按键反馈

从主界面选择语言，再选择「新手入门」或「段落练习」。入门每轮三句，键盘对照区用绿色高亮目标键。英文入门读取 Windows 的 Caps Lock 状态，大小写需要切换时先提示 Caps Lock，切换后提示字母键。遇到需要 Shift 的标点时，会提示按住 Shift 再按对应键，例如 Shift 加 `/` 输入 `?`。英文根据实际输入区分 `c` 和 `C`、`/` 和 `?`，入门空格显示为 `␣`。中文按推荐拼音逐键提示，候选词由 Windows 输入法提供。选中并提交后，游戏逐字核对汉字和标点，同音字也会区分。可用 Win+Space 切换输入法。

段落练习按原文顺序录入，句间空格和标点一并判定。练习中用红绿标记字符，隐藏桌宠预览和键盘引导。两种模式每次有效输入都前进一格，错字标红。Backspace 可以退回上一格，原来的输入仍计入成绩。中文拼音组合期间由系统输入法处理退格。计时从首次有效提交到整轮录入完成，入门换句时继续累计成绩。

首页的「自定义练习文本」先选择中文或英文，再导入照片、PDF、Word 或 UTF-8 .txt。核对只读预览后点击「开始练习」。需要改正文时，修改原文件并重新导入。保留原有空格与标点，换行用 ↵ 表示并按 Enter 录入，长文自动跟随当前输入位置。支持带 BOM 的 UTF-8 文件和 Windows 换行。中文练习可以用 Win+Space 切换输入法来录入半角字符。

照片与 PDF 由 Windows 本机 OCR 按所选语言识别，PDF 按页处理，支持扫描件。识别结果受画质影响，需在开始前核对。若提示缺少语言组件，请在 Windows「时间和语言 → 语言和区域」中安装对应语言的光学字符识别功能。照片支持 JPG、PNG、BMP 和 TIFF，HEIC 使用系统已安装的解码器。Word .docx 直接读取文档主正文，旧版 .doc 由 Windows 已注册的 Office 文档筛选器读取。

结算显示前三种常见错键，点击「查看全部错题」可翻页查看完整明细。「练我的易错键」从同语言短句里选择覆盖高频错键的题目。按 Enter 重练当前整轮，进度、计时和错题清零。

中英文各有 20 条原创短句和 5 段原创段落。中文入门每句 10 个汉字，中文段落超过 100 个汉字，标点单独计入练习。英文入门每句最多 10 词，英文段落超过 100 词。每段 3 至 5 句。入门题每次显示一行，段落顶格排版，现有题库的段落可在一页内看完。题库在 `src/PracticeBank.hpp`，每条记录保存编号、语言和正文，中文入门短句还标注了拼音片段。

游戏内「设置 → 外观与动效」可以选择黑猫、暹罗猫或橘白虎斑「黄粽子」，也可以调整交换动画、对峙配音和减少动态效果。游戏使用 Windows UI Automation 把这些操作交给正在运行的 Clack-Clack，原版负责播放交接并保存设置。独立练习模式可使用中英文练习。界面优先使用本机的快乐星球体，也可使用 Windows 的等线或黑体。

「键鼠与隐私」提供按键气泡、键帽刻字、暂停键鼠同步和隐私模式。「声音」提供键盘声开关、音色、音量及试听。带 Clack-Clack 的构建会在本地提取并校验原版 MX Clear 和 MX Blue 键盘录音，练习按键由 C++ 和 raylib 播放。独立练习可复用已提取的录音，音效偏好保存在本机用户目录。

- `TypingSession` 保存练习句子，管理字符判定、进度、计时、统计和重置。
- `WindowsInput` 定位系统输入法的候选窗，保护输入法使用的控制键。已提交字符统一由 raylib 读取。
- `ClackCompanion` 负责启动 Clack-Clack、显示它的原版窗口预览，并在退出时关闭该进程。

## 参考资料

- [raylib 5.5 发布页](https://github.com/raysan5/raylib/releases/tag/5.5) · zlib 许可，构建目录保留 `raylib-LICENSE.txt`。
- [Clack-Clack 官方 Windows 发布页](https://github.com/Chingyim/Clack-Clack/releases/tag/v0.2.35) · 原版程序按需从上游下载，项目仓库保存课程练习和窗口联动代码。
- [金山打字通官网](https://www.51dzt.com/) · 练习设计参考。
