#ifndef LOG_H
#define LOG_H

#include <stddef.h>
#include <time.h>

#define USER_LEN 32
#define IP_LEN   46
#define PATH_LEN 260

typedef struct {
    time_t ts;              /*解析后的时间戳*/
    char   user[USER_LEN];
    char   ip[IP_LEN];
    int    success;         /*1=成功，0=失败*/
} LogEntry;

typedef struct {
    LogEntry *items;
    size_t    count;
    size_t    capacity;
} LogArray;

/*初始化动态数组，cap为0时使用默认容量。成功返回1*/
int log_array_init(LogArray *arr, size_t cap);

/*追加一条日志，成功返回1，内存不足返回0*/
int log_array_push(LogArray *arr, const LogEntry *entry);

/*释放内部内存，把字段清零*/
void log_array_free(LogArray *arr);

/*
读取CSV日志
0成功，-1文件打不开，-2内存不足，-3读取错误
bad_lines返回坏行数量（可为NULL）
*/
int log_load_csv(const char *path, LogArray *out, int *bad_lines);

#endif /*LOG_H*/
