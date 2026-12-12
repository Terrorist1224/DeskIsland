## AudioDeviceCmdlets

`src/features/audio/service.cpp` 中的 Windows PolicyConfig COM 接口声明参考此项目。
来源：https://github.com/frgnca/AudioDeviceCmdlets

Copyright (c) 2016-2022 Francois Gendron <fg@frgn.ca>

该接口声明采用 MIT License：

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.


## Micula

[helloyork/micula](https://github.com/helloyork/micula/tree/d77ca6afd24b47cf76a3c298d5ed908f855251b9) 的部分头文件随源码分发，版权归 helloyork。完整 [MIT 许可](third_party/micula/LICENSE) 随附。

本地调整了 window.h。Surface::CreateDevice 支持外部合成目标，供系统背景画刷与前景共享圆角裁剪。回退路径中 CreateTargetForHwnd 使用 FALSE 以允许 Win32 日期控件位于合成内容上方。Direct2D 文本调用显式使用 DrawTextW，适配本工程的 Unicode 头文件顺序。

## DeskIsland 1.6.4

界面布局、原始配色、业务规则及配置兼容参照原项目。见根目录 [MIT 许可](LICENSE)。
