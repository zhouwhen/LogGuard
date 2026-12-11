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
