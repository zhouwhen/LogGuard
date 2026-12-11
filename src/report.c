#include "report.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "util.h"

/*某个IP的失败次数，只在TopN里用，所以不放进头文件 */
typedef struct {
    char ip[IP_LEN];
    int  fail_count;
} IpStat;

static int cmp_ip_then_ts(const void *pa, const void *pb)
{
    const LogEntry *a = *(const LogEntry *const *)pa;
    const LogEntry *b = *(const LogEntry *const *)pb;
    int c = strcmp(a->ip, b->ip);

    if (c != 0) {
        return c;
    }
    if (a->ts < b->ts) {
        return -1;
    }
    if (a->ts > b->ts) {
        return 1;
    }
    return 0;
}

static int cmp_user_then_ts(const void *pa, const void *pb)
{
    const LogEntry *a = *(const LogEntry *const *)pa;
    const LogEntry *b = *(const LogEntry *const *)pb;
    int c = strcmp(a->user, b->user);

    if (c != 0) {
        return c;
    }
    if (a->ts < b->ts) {
        return -1;
    }
    if (a->ts > b->ts) {
        return 1;
    }
    return 0;
}

/* 元素是 IpStat 本身（不是指针），直接强转就行 */
static int cmp_ip_stat_desc(const void *pa, const void *pb)
{
    const IpStat *a = (const IpStat *)pa;
    const IpStat *b = (const IpStat *)pb;

    if (a->fail_count != b->fail_count) {
        return (a->fail_count < b->fail_count) ? 1 : -1;
    }
    return strcmp(a->ip, b->ip);
}

static int collect_entries(const LogArray *logs, int only_fail,
                           const LogEntry ***out_items, size_t *out_count)
{
    const LogEntry **items;
    size_t n = 0;
    size_t i;

    *out_items = NULL;
    *out_count = 0;
    if (logs == NULL || logs->count == 0) {
        return 0;
    }

    items = (const LogEntry **)malloc(logs->count * sizeof *items);
    if (items == NULL) {
        return -1;
    }

    for (i = 0; i < logs->count; ++i) {
        if (!only_fail || !logs->items[i].success) {
            items[n++] = &logs->items[i];
        }
    }

    if (n == 0) {
        free(items);
        return 0;
    }

    *out_items = items;
    *out_count = n;
    return 0;
}

/* 注意：会先按 ip 排序，调用方要接受 items 顺序被改变 */
static size_t count_distinct_ip(const LogEntry **items, size_t n)
{
    size_t distinct;
    size_t i;

    if (items == NULL || n == 0) {
        return 0;
    }

    qsort(items, n, sizeof *items, cmp_ip_then_ts);
    distinct = 1;
    for (i = 1; i < n; ++i) {
        if (strcmp(items[i - 1]->ip, items[i]->ip) != 0) {
            ++distinct;
        }
    }
    return distinct;
}

static size_t count_distinct_user(const LogEntry **items, size_t n)
{
    size_t distinct;
    size_t i;

    if (items == NULL || n == 0) {
        return 0;
    }

    qsort(items, n, sizeof *items, cmp_user_then_ts);
    distinct = 1;
    for (i = 1; i < n; ++i) {
        if (strcmp(items[i - 1]->user, items[i]->user) != 0) {
            ++distinct;
        }
    }
    return distinct;
}

void report_compute_stats(const LogArray *logs, LogStats *stats)
{
    const LogEntry **all = NULL;
    size_t n = 0;
    size_t i;

    if (stats == NULL) {
        return;
    }
    memset(stats, 0, sizeof *stats);
    if (logs == NULL) {
        return;
    }

    stats->total = logs->count;
    for (i = 0; i < logs->count; ++i) {
        if (logs->items[i].success) {
            ++stats->success;
        } else {
            ++stats->fail;
        }
    }

    if (collect_entries(logs, 0, &all, &n) == 0 && n > 0) {
        stats->distinct_ip = count_distinct_ip(all, n);
        stats->distinct_user = count_distinct_user(all, n);
        free(all);
    }
}

static void write_stats(FILE *out, const LogStats *st)
{
    double rate;

    if (out == NULL || st == NULL) {
        return;
    }
    rate = (st->total == 0)
           ? 0.0
           : ((double)st->fail * 100.0 / (double)st->total);

    fprintf(out, "[统计]\n");
    fprintf(out, "总条数     :%zu\n", st->total);
    fprintf(out, "成功次数   :%zu\n", st->success);
    fprintf(out, "失败次数   :%zu\n", st->fail);
    fprintf(out, "失败率     :%.2f%%\n", rate);
    fprintf(out, "不同 IP 数 :%zu\n", st->distinct_ip);
    fprintf(out, "不同账号数 :%zu\n", st->distinct_user);
}

static void write_alerts(FILE *out, const AlertArray *alerts)
{
    char start_buf[32];
    char end_buf[32];
    size_t i;

    if (out == NULL || alerts == NULL) {
        return;
    }

    fprintf(out, "\n[告警]\n");
    if (alerts->count == 0) {
        fprintf(out, "未发现异常\n");
        return;
    }

    for (i = 0; i < alerts->count; ++i) {
        const Alert *a = &alerts->items[i];

        format_time(a->start_ts, start_buf, sizeof start_buf);
        format_time(a->end_ts, end_buf, sizeof end_buf);

        fprintf(out, "[%zu] %s\n", i + 1, alert_type_name(a->type));
        fprintf(out, "     账号 :%s\n", a->user);
        fprintf(out, "     IP   :%s\n", a->ip);
        fprintf(out, "     时间 :%s ~ %s\n", start_buf, end_buf);
        fprintf(out, "     计数 :%d\n", a->count);
    }
}

static int write_top_ips(FILE *out, const LogArray *logs, int top_n)
{
    const LogEntry **fails = NULL;
    IpStat *stats = NULL;
    size_t n = 0;
    size_t stat_count = 0;
    size_t limit;
    size_t i;

    if (out == NULL || logs == NULL || top_n <= 0) {
        return 0;
    }

    fprintf(out, "\n[Top %d 攻击源（按失败次数）]\n", top_n);

    if (collect_entries(logs, 1, &fails, &n) != 0) {
        fprintf(out, "内存不足，无法统计\n");
        return 0;
    }
    if (n == 0) {
        fprintf(out, "无失败记录\n");
        return 1;
    }

    qsort(fails, n, sizeof *fails, cmp_ip_then_ts);

    stats = (IpStat *)malloc(n * sizeof *stats);
    if (stats == NULL) {
        free(fails);
        fprintf(out, "内存不足，无法统计\n");
        return 0;
    }

    for (i = 0; i < n; ++i) {
        if (stat_count > 0 &&
            strcmp(stats[stat_count - 1].ip, fails[i]->ip) == 0) {
            ++stats[stat_count - 1].fail_count;
        } else {
            snprintf(stats[stat_count].ip, sizeof stats[stat_count].ip,
                     "%s", fails[i]->ip);
            stats[stat_count].fail_count = 1;
            ++stat_count;
        }
    }
    free(fails);
    fails = NULL;

    qsort(stats, stat_count, sizeof *stats, cmp_ip_stat_desc);

    limit = ((size_t)top_n < stat_count) ? (size_t)top_n : stat_count;
    for (i = 0; i < limit; ++i) {
        fprintf(out, "%2zu. %-15s失败%d次\n",
                i + 1, stats[i].ip, stats[i].fail_count);
    }

    free(stats);
    return 1;
}

void report_print_stats(const LogArray *logs)
{
    LogStats st;

    report_compute_stats(logs, &st);
    write_stats(stdout, &st);
}

void report_print_top_ips(const LogArray *logs, int top_n)
{
    write_top_ips(stdout, logs, top_n);
}

void report_print_alerts(const AlertArray *alerts)
{
    write_alerts(stdout, alerts);
}

int report_export(const char *path, const LogArray *logs,
                  const AlertArray *alerts, const Config *cfg)
{
    FILE *fp;
    LogStats st;
    char now_buf[32];

    if (path == NULL || logs == NULL || alerts == NULL || cfg == NULL) {
        return 0;
    }

    fp = fopen(path, "w");
    if (fp == NULL) {
        return 0;
    }

    report_compute_stats(logs, &st);
    format_time(time(NULL), now_buf, sizeof now_buf);

    fprintf(fp, "===== LogGuard 登录日志审计报告 =====\n");
    fprintf(fp, "生成时间 : %s\n", now_buf);
    fprintf(fp, "检测参数 : 窗口%d秒/失败阈值%d/不同IP阈值%d/Top%d\n",
            cfg->window_sec, cfg->fail_threshold,
            cfg->distinct_ip_threshold, cfg->top_n);

    write_stats(fp, &st);
    write_alerts(fp, alerts);
    write_top_ips(fp, logs, cfg->top_n);

    if (fclose(fp) != 0) {
        return 0;
    }
    return 1;
}
