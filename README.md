# LogGuard

C语言课程大作业：登录日志审计与暴力破解检测工具。

读取CSV登录日志，统计登录情况，按三条规则识别异常登录，输出告警列表和TopN攻击源，并可导出审计报告。

## 功能

- 加载CSV日志，逐行校验时间、用户名、IP、结果字段，坏行跳过并计数
- 统计：总条数、成功数、失败数、失败率、不同IP数、不同账号数
- 规则 A：同一IP在窗口时间内失败次数达到阈值（暴力破解）
- 规则 B：同一账号在窗口时间内被多个不同IP失败登录（撞库）
- 规则 C：同一账号连续多次失败后成功（可疑成功）
- TopN攻击源：按失败次数排序输出
- 导出 `report.txt`，含统计、告警、TopN
- 菜单交互与命令行参数两种使用方式

## 目录结构

```text
LogGuard/
├── src/
│   ├── main.c      菜单、命令行参数、流程编排
│   ├── log.c/.h    日志结构体、动态数组、CSV 解析
│   ├── detect.c/.h 三条检测规则、告警数组
│   ├── report.c/.h 统计、Top N、报告导出
│   └── util.c/.h   时间解析、IP 校验、安全输入
├── data/
│   ├── sample.log             20 条正常数据
│   ├── brute.log              规则 A 测试
│   ├── stuffing.log           规则 B 测试
│   ├── success_after_fail.log 规则 C 测试
│   └── bad.log                坏行测试
├── tests/expected.md 测试用例与预期结果
├── build.bat         Windows 编译脚本
└── README.md

