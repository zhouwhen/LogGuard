#ifndef REPORT_H
#define REPORT_H

#include <stddef.h>

#include "detect.h"
#include "log.h"

/*统计结果，report内部算好、外部直接读*/
typedef struct {
    size_t total;          /* 总条数 */
    size_t success;        /* 成功次数 */
    size_t fail;           /* 失败次数 */
    size_t distinct_ip;    /* 不同 IP 数 */
    size_t distinct_user;  /* 不同账号数 */
} LogStats;

/*统计：只读logs，把结果写进stats*/
void report_compute_stats(const LogArray *logs, LogStats *stats);

/*打印到屏幕*/
void report_print_stats(const LogArray *logs);
void report_print_top_ips(const LogArray *logs, int top_n);
void report_print_alerts(const AlertArray *alerts);

/*
导出报告到path
返回1=成功，0=参数非法或文件打不开/写失败
*/
int report_export(const char *path, const LogArray *logs,
                  const AlertArray *alerts, const Config *cfg);

#endif /* REPORT_H */
