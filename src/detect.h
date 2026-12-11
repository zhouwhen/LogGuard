#ifndef DETECT_H
#define DETECT_H

#include <stddef.h>
#include <time.h>

#include "log.h"

typedef enum {
    ALERT_BRUTE_FORCE,          /*规则A：同IP短时间多次失败 */
    ALERT_CREDENTIAL_STUFFING,  /*规则B：同账号被多IP失败登录 */
    ALERT_SUSPICIOUS_SUCCESS    /*规则C：多次失败后突然成功 */
} AlertType;

typedef struct {
    AlertType type;
    char      user[USER_LEN];
    char      ip[IP_LEN];
    time_t    start_ts;
    time_t    end_ts;
    int       count;
} Alert;

typedef struct {
    Alert *items;
    size_t count;
    size_t capacity;
} AlertArray;

typedef struct {
    int  window_sec;             /*时间窗口秒数，默认300*/
    int  fail_threshold;         /*规则A/C的失败次数阈值，默认5*/
    int  distinct_ip_threshold;  /*规则B的不同IP数阈值，默认5*/
    int  top_n;                  /*Top N输出条数，默认10*/
    char input_path[PATH_LEN];
    char output_path[PATH_LEN];
} Config;

/*把Config填成默认值*/
void config_default(Config *cfg);

/*把告警类型转成中文，方便打印*/
const char *alert_type_name(AlertType type);

/*告警动态数组：初始化/追加/释放，规则和log一样*/
int  alert_array_init(AlertArray *arr, size_t cap);
int  alert_array_push(AlertArray *arr, const Alert *alert);
void alert_array_free(AlertArray *arr);

/*
跑完三条规则，把命中的告警追加到alerts里
要求alerts已经用alert_array_init初始化过

返回1=成功（不代表有告警），0=内存不足
*/
int detect_all(const LogArray *logs, const Config *cfg, AlertArray *alerts);

#endif /* DETECT_H */
