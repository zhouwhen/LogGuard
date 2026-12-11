# 报错词典

记录我在LogGuard过程中真实遇到的错误、误解和修正。

## 1. `char` 传给 `tolower` / `isspace` / `isdigit` 报错或行为异常

- 现象：编译器警告 `array subscript has type 'char'`，或者程序在某些输入下崩溃。
- 原因：`char` 在部分平台是有符号的，字节值大于 127 时会变成负数，`ctype.h` 的函数只接受 `unsigned char` 范围或 `EOF`，传负数属于未定义行为。
- 修正：一律写成 `tolower((unsigned char)c)`。

## 2. 头文件被重复包含导致 `redefinition` 报错

- 现象：`error: redefinition of 'struct LogEntry'`。
- 原因：同一个 `.h` 通过多条 include 路径被引入同一个 `.c`，结构体被定义两次。
- 修正：每个 `.h` 都加 `#ifndef XXX_H / #define XXX_H / #endif` 头文件保护。

## 3. `strcpy` / `strcat` 写越界

- 现象：程序偶尔崩溃，或别的变量莫名其妙被改。
- 原因：目标缓冲区装不下源字符串 + 结尾 `\0`，多出的字节写到了相邻内存。
- 修正：所有字符串拷贝都用 `snprintf(dst, sizeof dst, "%s", src)`。

## 4. `scanf("%d")` 遇到非数字后死循环

- 现象：菜单输入 `abc` 后程序疯狂刷屏，停不下来。
- 原因：`scanf` 读失败时不会把非法字符从输入缓冲区拿走，下一次读到的还是同样的 `abc`。
- 修正：统一用 `fgets` 读整行，再用 `strtol` 解析。

## 5. 头文件里用 `const int` 定义数组长度报错

- 现象：`error: variably modified 'user' at file scope`。
- 原因：C 里 `const int` 不是编译期常量，不能用来确定数组大小（C++ 可以，C 不行）。
- 修正：用 `#define USER_LEN 32` 这种宏，或 `enum { USER_LEN = 32 };`。

## 6. `realloc` 失败时直接赋回原指针，导致内存泄漏

- 现象：程序没崩，但内存占用只涨不降，任务管理器里能看到。
- 原因：`p = realloc(p, n)` 失败时返回 `NULL`，原地址被覆盖，那块内存再也无法释放。
- 修正：`T *tmp = realloc(p, n); if (tmp == NULL) { ... } p = tmp;`

## 7. `free` 之后继续用指针

- 现象：偶尔崩溃，或者数据被莫名其妙改掉，调试时难以复现。
- 原因：`free` 只归还内存，指针里还留着旧地址（悬垂指针），那块内存可能已被别处复用。
- 修正：`free(p); p = NULL;` 之后所有使用前都判空。

## 8. `sscanf` 的 `%[^,]` 不写宽度，缓冲区溢出

- 现象：遇到超长用户名时程序崩溃或数据错乱。
- 原因：`%[^,]` 默认不限宽度，输入多长就写多长，直接冲垮定长数组。
- 修正：宽度必须写成“缓冲区大小 − 1”，如 `char user[32]` 配 `%31[^,]`，留一位给 `\0`。

## 9. 结构体里的 `char user[32]` 不能用 `=` 赋值

- 现象：`error: assignment to expression with array type`。
- 原因：数组不是可赋值对象，数组名在表达式里退化成指针，但指针本身不是数组。
- 修正：用 `snprintf(dst, sizeof dst, "%s", src)` 或 `memcpy` 拷贝内容。

## 10. UTF-8 BOM 让第一行永远解析失败

- 现象：日志第一行无论内容多正常都被计入坏行，用十六进制查看器才能看到开头多了 `EF BB BF`。
- 原因：Windows 记事本保存 UTF-8 时自动加 BOM，`sscanf` 把它当成时间字段的一部分。
- 修正：读第一行时检测并跳过前三个字节。

## 11. 空文件被提交进仓库

- 现象：`git show --stat` 显示 `src/log.c | 0`，代码根本没进仓库，编译时报“函数未定义”。
- 原因：git 不检查文件内容，创建了文件没粘贴内容也能 `git add`。
- 修正：提交前跑 `git diff --cached --stat`，看到 `0` 行就要停下来检查；已提交但未推送时，可用 `git reset --soft HEAD~1` 撤回这次提交重新做。

## 12. `qsort` 比较函数签名写错

- 现象：`warning: passing argument 4 of 'qsort' from incompatible pointer type`，排序结果乱七八糟或直接崩溃。
- 原因：比较函数必须是 `int f(const void *, const void *)`；且元素本身是指针时，参数实际是“指针的地址”，要解引用一次才拿到元素。
- 修正：`const LogEntry *a = *(const LogEntry *const *)pa;`

## 13. 比较函数用 `return a - b;` 造成溢出

- 现象：大数据量下排序结果不稳定，个别元素位置错乱。
- 原因：两个大整数相减可能超出 `int` 范围，结果被截断。
- 修正：用 `if (a < b) return -1; if (a > b) return 1; return 0;`。

## 14. 滑动窗口命中后不移动左边界，产生重复告警

- 现象：一波 6 次失败报出 3 条重叠告警，报告里全是噪音。
- 原因：窗口只往前走右边界，同一批数据被反复判定命中。
- 修正：命中后 `left = right + 1`，保证一波攻击只报一条。

## 15. 函数中间 `return` 前忘记 `free`，内存泄漏

- 现象：程序功能正常，但长时间运行内存只涨不降。
- 原因：`malloc` 之后某个分支提前 `return`，释放语句没被执行。
- 修正：让 `malloc` 和 `free` 在同一个函数里，`free` 放在所有 `return` 之前；或用 `goto cleanup` 统一收尾。

## 16. 用 `%d` 打印 `size_t` 变量

- 现象：`warning: format '%d' expects argument of type 'int', but argument has type 'size_t'`，64 位下数值可能被截断。
- 原因：`size_t` 的宽度和 `int` 不一定相同，格式符必须匹配实际类型。
- 修正：`size_t` 一律用 `%zu`。

## 17. 整数相除得到 0，失败率永远显示 0.00%

- 现象：明明有失败记录，失败率却打印 0.00。
- 原因：`size_t / size_t` 是整数除法，`1 / 3` 得 `0`。
- 修正：先转浮点：`(double)fail * 100.0 / (double)total`。

## 18. `undefined reference to ...` 链接错误

- 现象：单个 `.c` 用 `-c` 编译没问题，最后整体编译时报一堆“未定义的引用”。
- 原因：函数只有声明（头文件）没有实现（`.c` 没被加进编译命令），或文件名拼错、路径不对。
- 修正：检查 `gcc` 命令里是否包含所有 `.c`；用 `src/*.c` 通配要确认文件真的在那。

## 19. `qsort` 比较函数强转层级搞错（元素是结构体 vs 元素是指针）

- 现象：编译只有警告，但排序结果混乱，Top N 顺序完全不对。
- 原因：元素是指针时 `pa` 是“指针的地址”，要 `*(T *const *)pa` 解引用两次；元素是结构体时 `pa` 就是结构体地址，`(T *)pa` 即可。
- 修正：先看数组元素类型，再决定解引用几次。

## 20. `fopen` 失败不检查，后续写文件崩溃

- 现象：导出报告时程序直接闪退，没有任何提示。
- 原因：`fopen` 返回 `NULL`，把 `NULL` 传给 `fprintf`/`fclose` 是未定义行为。
- 修正：`if (fp == NULL) { return 0; }` 之后再操作，并给用户可读的提示。

## 21. 提示语没有换行，看起来像程序卡死

- 现象：运行后屏幕空白或只有上一屏内容，实际程序在等输入。
- 原因：`stdout` 连终端时是行缓冲，没有 `\n` 就不会立刻输出。
- 修正：`printf("请选择: "); fflush(stdout);`。

## 22. `fgets` / 自定义 `read_line` 返回 0 后菜单无限刷屏

- 现象：按 `Ctrl+Z` 后菜单疯狂滚动，CPU 占用飙升。
- 原因：输入结束（EOF）后每次读都立刻返回失败，循环没有退出条件。
- 修正：`read_line` 返回 0 时直接 `return`，退出循环。

## 23. `--input` 后面没给值，程序崩溃

- 现象：只敲 `audit.exe --input` 时程序闪退。
- 原因：`argv[argc]` 是 `NULL`，取 `argv[i + 1]` 拿到空指针再拿去 `strcmp`/`snprintf`。
- 修正：每次取下一个参数前判断 `if (i + 1 >= argc) 报错返回`。

## 24. 改了检测参数但忘了让旧告警失效

- 现象：窗口从 300 改成 60 后直接导出，报告里参数写 60，告警却是按 300 算的。
- 原因：`alerts` 还是上一次的结果，没有标记失效。
- 修正：修改参数时把 `detected` 置 0，查看/导出前检查该标志。

## 25. `echo xxx >> .gitignore` 导致文件变成 UTF-16

- 现象：`.gitignore` 里明明写了规则，`git status` 仍然显示那些文件。
- 原因：Windows 下 `echo` 重定向生成的是 UTF-16LE 编码，git 读不出规则。
- 修正：用编辑器手动编辑 `.gitignore`，保存为 UTF-8。

## 26. PowerShell 里直接敲 `audit.exe` 提示找不到命令

- 现象：`audit.exe : 无法将"audit.exe"项识别为 cmdlet...`，但文件确实在当前目录。
- 原因：PowerShell 不在当前目录搜索可执行文件（安全设计，防止当前目录的同名恶意程序被误执行）；`PATH` 里也不含 `.`。
- 修正：加 `.\` 前缀，即 `.\audit.exe --input data/sample.log`。cmd 和 Git Bash 会搜当前目录，所以两种 shell 的写法不同。

## 27. 告警里的计数比失败总数少，误以为漏算

- 现象：`brute.log` 有 6 次失败，告警计数却是 5。
- 原因：滑动窗口在“刚达到阈值”的那条就触发告警，随后 `left = right + 1` 把这一波截断，同一波后续记录不再计入；这是避免重复告警的设计，不是漏算。
- 修正：不需要改代码；想验证可以调高 `--threshold` 观察计数变化，并在报告中说明这一语义。

## 28. 程序输出中文变成"宸插姞杞"这类怪字

- 现象：PowerShell 里运行程序，中文全部变成一长串生僻字和 `?`；但导出的 `report.txt` 用 VSCode 打开是正常的。
- 原因：源码和 gcc 编译产物里的字符串是 UTF-8（汉字 3 字节），中文 Windows 控制台默认代码页 936（GBK，汉字 2 字节），用 GBK 去解 UTF-8 字节导致整段错位，每个汉字位置变成 3 个无关字。
- 修正：先 `chcp 65001` 临时切换；长期方案是在 `main` 开头调用 `SetConsoleOutputCP(CP_UTF8);`（需 `#ifdef _WIN32` 包住，include `<windows.h>`）。文件内容本身不需要改，因为它一直是正确的 UTF-8。
