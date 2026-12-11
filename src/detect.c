#include "detect.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void config_default(Config *cfg)
{
    if (cfg == NULL) {
        return;
    }
    cfg->window_sec = 300;
    cfg->fail_threshold = 5;
    cfg->distinct_ip_threshold = 5;
    cfg->top_n = 10;
    snprintf(cfg->input_path, sizeof cfg->input_path, "%s", "data/sample.log");
    snprintf(cfg->output_path, sizeof cfg->output_path, "%s", "report.txt");
}

const char *alert_type_name(AlertType type)
{
    switch (type) {
    case ALERT_BRUTE_FORCE:
        return "暴力破解";
    case ALERT_CREDENTIAL_STUFFING:
        return "撞库";
    case ALERT_SUSPICIOUS_SUCCESS:
        return "失败后成功";
    default:
        return "未知类型";
    }
}

int alert_array_init(AlertArray *arr, size_t cap)
{
    if (arr == NULL) {
        return 0;
    }
    arr->count = 0;
    arr->capacity = (cap == 0) ? 8 : cap;
    arr->items = (Alert *)malloc(arr->capacity * sizeof *arr->items);
    if (arr->items == NULL) {
        arr->capacity = 0;
        return 0;
    }
    return 1;
}

int alert_array_push(AlertArray *arr, const Alert *alert)
{
    if (arr == NULL || alert == NULL) {
        return 0;
    }
    if (arr->count == arr->capacity) {
        size_t new_capacity = (arr->capacity == 0) ? 8 : arr->capacity * 2;
        Alert *tmp;

        if (new_capacity < arr->capacity ||
            new_capacity > SIZE_MAX / sizeof *arr->items) {
            return 0;
        }
        tmp = (Alert *)realloc(arr->items, new_capacity * sizeof *tmp);
        if (tmp == NULL) {
            return 0;
        }
        arr->items = tmp;
        arr->capacity = new_capacity;
    }
    arr->items[arr->count++] = *alert;
    return 1;
}

void alert_array_free(AlertArray *arr)
{
    if (arr == NULL) {
        return;
    }
    free(arr->items);
    arr->items = NULL;
    arr->count = 0;
    arr->capacity = 0;
}

/*
 * 挑出要处理的日志，把它们的地址存进一个指针数组。
 * only_fail 为 1 时只要失败记录，为 0 时全部都要。
 * 返回 0 成功（count 可能为 0，此时 *out_items 为 NULL），-1 内存不足。
 */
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

/* 统计 [left, right] 这段里有多少个不同的 IP（先正确，后优化） */
static int count_distinct_ip(const LogEntry **fails, size_t left, size_t right)
{
    int distinct = 0;
    size_t k;

    for (k = left; k <= right; ++k) {
        size_t m;
        int seen = 0;
        for (m = left; m < k; ++m) {
            if (strcmp(fails[m]->ip, fails[k]->ip) == 0) {
                seen = 1;
                break;
            }
        }
        if (!seen) {
            ++distinct;
        }
    }
    return distinct;
}

static int push_alert(AlertArray *alerts, AlertType type, const LogEntry *anchor,
                      time_t start_ts, time_t end_ts, int count)
{
    Alert alert;

    memset(&alert, 0, sizeof alert);
    alert.type = type;
    snprintf(alert.user, sizeof alert.user, "%s", anchor->user);
    snprintf(alert.ip, sizeof alert.ip, "%s", anchor->ip);
    alert.start_ts = start_ts;
    alert.end_ts = end_ts;
    alert.count = count;

    return alert_array_push(alerts, &alert);
}

/* 规则 A：同一 IP 在 window_sec 内失败次数达到 fail_threshold */
static int detect_brute_force(const LogEntry **fails, size_t n,
                              const Config *cfg, AlertArray *alerts)
{
    size_t group_start = 0;

    if (n == 0) {
        return 1;
    }
    qsort(fails, n, sizeof *fails, cmp_ip_then_ts);

    while (group_start < n) {
        size_t group_end = group_start;
        size_t left = group_start;
        size_t right;

        while (group_end < n &&
               strcmp(fails[group_end]->ip, fails[group_start]->ip) == 0) {
            ++group_end;
        }

        for (right = group_start; right < group_end; ++right) {
            while (fails[right]->ts - fails[left]->ts > cfg->window_sec) {
                ++left;
            }
            if ((int)(right - left + 1) >= cfg->fail_threshold) {
                if (!push_alert(alerts, ALERT_BRUTE_FORCE, fails[right],
                                fails[left]->ts, fails[right]->ts,
                                (int)(right - left + 1))) {
                    return 0;
                }
                left = right + 1;
            }
        }

        group_start = group_end;
    }
    return 1;
}

/* 规则 B：同一账号在 window_sec 内被 distinct_ip_threshold 个不同 IP 失败 */
static int detect_stuffing(const LogEntry **fails, size_t n,
                           const Config *cfg, AlertArray *alerts)
{
    size_t group_start = 0;

    if (n == 0) {
        return 1;
    }
    qsort(fails, n, sizeof *fails, cmp_user_then_ts);

    while (group_start < n) {
        size_t group_end = group_start;
        size_t left = group_start;
        size_t right;

        while (group_end < n &&
               strcmp(fails[group_end]->user, fails[group_start]->user) == 0) {
            ++group_end;
        }

        for (right = group_start; right < group_end; ++right) {
            size_t span;
            int distinct;

            while (fails[right]->ts - fails[left]->ts > cfg->window_sec) {
                ++left;
            }

            span = right - left + 1;
            if ((int)span < cfg->distinct_ip_threshold) {
                continue;
            }

            distinct = count_distinct_ip(fails, left, right);
            if (distinct >= cfg->distinct_ip_threshold) {
                if (!push_alert(alerts, ALERT_CREDENTIAL_STUFFING, fails[right],
                                fails[left]->ts, fails[right]->ts, distinct)) {
                    return 0;
                }
                left = right + 1;
            }
        }

        group_start = group_end;
    }
    return 1;
}

/* 规则 C：同一账号连续失败达到 fail_threshold 次之后又成功 */
static int detect_suspicious_success(const LogEntry **all, size_t n,
                                     const Config *cfg, AlertArray *alerts)
{
    const char *current_user = NULL;
    int fail_count = 0;
    time_t first_fail_ts = 0;
    size_t i;

    if (n == 0) {
        return 1;
    }
    qsort(all, n, sizeof *all, cmp_user_then_ts);

    for (i = 0; i < n; ++i) {
        const LogEntry *entry = all[i];

        if (current_user == NULL || strcmp(current_user, entry->user) != 0) {
            current_user = entry->user;
            fail_count = 0;
        }

        if (!entry->success) {
            if (fail_count == 0) {
                first_fail_ts = entry->ts;
            }
            ++fail_count;
            continue;
        }

        if (fail_count >= cfg->fail_threshold) {
            if (!push_alert(alerts, ALERT_SUSPICIOUS_SUCCESS, entry,
                            first_fail_ts, entry->ts, fail_count)) {
                return 0;
            }
        }
        fail_count = 0;
    }
    return 1;
}

int detect_all(const LogArray *logs, const Config *cfg, AlertArray *alerts)
{
    const LogEntry **fails = NULL;
    const LogEntry **all = NULL;
    size_t fail_count = 0;
    size_t all_count = 0;
    int ok;

    if (logs == NULL || cfg == NULL || alerts == NULL) {
        return 0;
    }

    if (collect_entries(logs, 1, &fails, &fail_count) != 0) {
        return 0;
    }
    ok = detect_brute_force(fails, fail_count, cfg, alerts) &&
         detect_stuffing(fails, fail_count, cfg, alerts);
    free(fails);
    fails = NULL;
    if (!ok) {
        return 0;
    }

    if (collect_entries(logs, 0, &all, &all_count) != 0) {
        return 0;
    }
    ok = detect_suspicious_success(all, all_count, cfg, alerts);
    free(all);
    all = NULL;

    return ok;
}
