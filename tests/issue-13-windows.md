# Issue #13 Windows 验收

在独立工作目录运行。

```powershell
.\build-windows.ps1
.\build\windows\CatPawTyping.exe --practice-only
```

## 正常流程

1. 从首页进入「自定义练习文本」，导入 `tests/fixtures/issue-13-en.txt`。样例正文为 `A cat naps.`，末尾没有换行。应用先显示只读预览。确认在预览区键入或按 Ctrl+V 都不会改变正文。
2. 点击「开始练习」。首格故意输入大写 X，确认目标字符变红且下一格亮起。按 Backspace，输入整句。结算应为 11／12（91.7%），错题显示应输 A、实际输入 X。按 Enter，确认同一正文从首格开始，用时和反馈已清零。
3. 返回预览，导入 `tests/fixtures/issue-13-zh.txt`。此文件带 UTF-8 BOM，使用 CRLF，最后一行无换行。用 Windows 拼音输入法依次提交「你好」「，」、按 Enter 换行，再提交「小猫」「。」。应得到 7／7（100%）。按 Enter 再次检查重练。
4. 将中文样例的两行分别保存为 Word 正文和扫描 PDF，或拍摄这两行文字，导入后先核对预览再开始。图片和 PDF 使用 Windows OCR，请安装中文和英文光学字符识别组件。

5. 导入含有「你好， where are you?」的照片。确认可从同一入口导入，中英文在同一行，两个英文词间各一格，单词内部没有空格。练习时提交中文、切换到英文完成余下正文，再按 Enter 检查重练。

## 校验与长文

在验收目录生成辅助文件。

```powershell
[IO.File]::WriteAllText((Join-Path $PWD 'blank.txt'), " `r`n ")
[IO.File]::WriteAllBytes((Join-Path $PWD 'invalid.txt'), [byte[]](0xED,0xA0,0x80))
[IO.File]::WriteAllText((Join-Path $PWD 'unsupported.txt'), 'A🙂')
[IO.File]::WriteAllText((Join-Path $PWD 'long.txt'), ((1..25 | ForEach-Object { 'A cat naps.' }) -join "`r`n"))
[IO.File]::WriteAllText((Join-Path $PWD 'locked.txt'), 'A cat naps.')
$lock = [IO.File]::Open((Join-Path $PWD 'locked.txt'), 'Open', 'Read', 'None')
# 保持窗口打开并尝试导入 locked.txt。验证后执行下面一行释放文件。
$lock.Dispose()
```

- 导入空白、无效编码或已独占打开的文件，应提示失败，并保留上次预览。
- 导入 `unsupported.txt` 后点击开始，应看到无法录入的字符编号与 Unicode 码位。重新导入英文样例后应可练习。
- 导入 `long.txt` 后滚动预览。开始练习并跨过第八行，检查当前高亮始终可见，填完应为 299／299。
