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
