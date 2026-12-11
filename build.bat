@echo off
chcp 65001 >nul
gcc -std=c11 -Wall -Wextra -O2 src\main.c src\log.c src\detect.c src\report.c src\util.c -o audit.exe
if errorlevel 1 (
    echo 编译失败
    exit /b 1
)
echo 编译成功: audit.exe
