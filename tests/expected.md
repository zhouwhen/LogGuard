# LogGuard 测试用例与预期结果

## 运行环境

- 操作系统：Windows10/11
- 编译器：gcc (MinGW-w64)，`gcc --version` 可查
- 编译命令：`gcc -std=c11 -Wall -Wextra src/main.c src/log.c src/detect.c src/report.c src/util.c -o audit.exe`
- 默认参数：窗口300秒，失败阈值5，不同IP阈值5，Top10

## 测试用例表

| 编号 | 输入文件 | 命令 | 预期结果 | 实际结果 |
|---|---|---|---|---|
| T1 | `data/sample.log` | `.\audit.exe --input data/sample.log --out report.txt` | 共20条，成功17，失败3，失败率15.00%，不同IP6，不同账号6，告警0条 | 待填 |
| T2 | `data/brute.log` | `.\audit.exe --input data/brute.log --out report.txt` | 共6条，全失败，告警1条，类型“暴力破解”，计数5，时间 10:00:00 ~ 10:01:20 | 待填 |
| T3 | `data/stuffing.log` | `.\audit.exe --input data/stuffing.log --out report.txt` | 共5条，全失败，告警1条，类型“撞库”，计数5（不同 IP），时间 11:00:00 ~ 11:02:00 | 待填 |
| T4 | `data/success_after_fail.log` | `.\audit.exe --input data/success_after_fail.log --out report.txt` | 共6条，成功1，失败5，告警1条，类型“失败后成功”，计数5，时间 09:00:00 ~ 09:50:00 | 待填 |
| T5 | `data/bad.log` | `.\audit.exe --input data/bad.log --out report.txt` | 加载1条，坏行6条，告警0条，程序不崩溃 | 待填 |
| T6 | `data/brute.log` | `.\audit.exe --input data/brute.log --window 60 --out report.txt` | 告警0条（6次失败跨度100秒，60秒窗口内最多4次，验证窗口边界为“≤ T”） | 待填 |
| T7 | `data/brute.log` | `.\audit.exe --input data/brute.log --threshold 6 --out report.txt` | 告警1条，计数6，时间 10:00:00 ~ 10:01:40（验证阈值可配置） | 待填 |
| T8 | 不存在的文件 | `.\audit.exe --input data/none.log` | 提示“加载失败/文件打不开”，退出码1 | 待填 |
| T9 | 非法数值 | `.\audit.exe --window abc --input data/sample.log` | 提示“--window 必须是1到86400之间的整数”，退出码1 | 待填 |
| T10 | 帮助 | `.\audit.exe --help` | 打印用法说明，退出码0 | 待填 |

## 预期结果说明

- T1 用来验证“正常数据不误报”：失败分散在不同账号和IP，每个账号失败次数均低于阈值，三条规则都不应触发。
- T2/T3/T4三份数据是刻意构造的，各自只触发一条规则，互不串扰：
  - T2 同一 IP100秒内6次失败，只触发A；
  - T3 同一账号120秒内被5个不同IP失败登录，每个IP只失败一次，只触发B；
  - T4 同一账号连续5次失败后成功，且失败间隔10分钟，任何300秒窗口内最多1次失败，只触发C。
- T5 覆盖五类坏行：字段不足、IP越界、月份非法、结果字段非法、2月30日（依赖mktime规整复查拦截），外加一行超过1023字符的超长行；空行与 `#` 注释行不计入坏行。
- T6/T7 是参数边界验证，T8/T9/T10 是命令行异常处理验证。

## 性能测试

| 行数 | 命令 | 耗时（秒） | 备注 |
|---|---|---|---|
| 100000 | `.\audit.exe --input data/big.log --out report.txt` | 待填 | 用 `Measure-Command { ... }` 计时 |
