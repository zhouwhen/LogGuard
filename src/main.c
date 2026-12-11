#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "detect.h"
#include "log.h"
#include "report.h"
#include "util.h"

#ifdef _WIN32
#include <windows.h>
#endif

/* 程序运行期间的全部状态，集中放一处 */
typedef struct {
    LogArray   logs;        /* 已加载的日志 */
    AlertArray alerts;      /* 最近一次检测的告警 */
    Config     cfg;         /* 检测参数与路径 */
    int        loaded;      /* 1 = logs 里有数据 */
    int        detected;    /* 1 = alerts 与当前参数一致 */
    int        bad_lines;   /* 上次加载时的坏行数 */
} AppState;

static void print_usage(const char *prog)
{
    printf("LogGuard 登录日志审计工具\n\n");
    printf("用法:\n");
    printf("  %s                        进入菜单模式\n", prog);
    printf("  %s --input <文件> [选项]   批处理模式，跑完直接退出\n\n", prog);
    printf("选项:\n");
    printf("  --input <文件>        日志 CSV 路径\n");
    printf("  --window <秒>         时间窗口，默认 300\n");
    printf("  --threshold <次数>    规则 A/C 的失败次数阈值，默认 5\n");
    printf("  --ip-threshold <个数> 规则 B 的不同 IP 数阈值，默认 5\n");
    printf("  --top <个数>         Top N 输出条数，默认 10\n");
    printf("  --out <文件>          报告输出路径，默认 report.txt\n");
    printf("  --help                显示本帮助\n\n");
    printf("示例:\n");
    printf("  %s --input data/sample.log --window 300 --threshold 5 "
           "--ip-threshold 5 --top 10 --out report.txt\n", prog);
}

/*
 * 解析命令行参数。
 * 返回 0 = 正常，1 = 请求帮助，-1 = 参数非法（缺值/未知/数值越界）。
 * has_input 返回 1 表示给了 --input，应走批处理模式。
 */
static int parse_args(int argc, char **argv, Config *cfg, int *has_input)
{
    int i;

    *has_input = 0;
    for (i = 1; i < argc; ++i) {
        const char *opt = argv[i];

        if (strcmp(opt, "--help") == 0 || strcmp(opt, "-h") == 0) {
            return 1;
        }
        if (strcmp(opt, "--input") == 0) {
            if (i + 1 >= argc) {
                printf("错误: --input 后面缺少文件路径\n");
                return -1;
            }
            snprintf(cfg->input_path, sizeof cfg->input_path, "%s", argv[++i]);
            *has_input = 1;
        } else if (strcmp(opt, "--window") == 0) {
            if (i + 1 >= argc) {
                printf("错误: --window 后面缺少数值\n");
                return -1;
            }
            if (!parse_int_range(argv[++i], 1, 86400, &cfg->window_sec)) {
                printf("错误: --window 必须是 1 到 86400 之间的整数\n");
                return -1;
            }
        } else if (strcmp(opt, "--threshold") == 0) {
            if (i + 1 >= argc) {
                printf("错误: --threshold 后面缺少数值\n");
                return -1;
            }
            if (!parse_int_range(argv[++i], 1, 1000, &cfg->fail_threshold)) {
                printf("错误: --threshold 必须是 1 到 1000 之间的整数\n");
                return -1;
            }
        } else if (strcmp(opt, "--ip-threshold") == 0) {
            if (i + 1 >= argc) {
                printf("错误: --ip-threshold 后面缺少数值\n");
                return -1;
            }
            if (!parse_int_range(argv[++i], 1, 1000, &cfg->distinct_ip_threshold)) {
                printf("错误: --ip-threshold 必须是 1 到 1000 之间的整数\n");
                return -1;
            }
        } else if (strcmp(opt, "--top") == 0) {
            if (i + 1 >= argc) {
                printf("错误: --top 后面缺少数值\n");
                return -1;
            }
            if (!parse_int_range(argv[++i], 1, 1000, &cfg->top_n)) {
                printf("错误: --top 必须是 1 到 1000 之间的整数\n");
                return -1;
            }
        } else if (strcmp(opt, "--out") == 0) {
            if (i + 1 >= argc) {
                printf("错误: --out 后面缺少文件路径\n");
                return -1;
            }
            snprintf(cfg->output_path, sizeof cfg->output_path, "%s", argv[++i]);
        } else {
            printf("错误: 未知参数 %s\n", opt);
            return -1;
        }
    }
    return 0;
}

/* 加载日志；成功返回 1，失败返回 0。会先清掉上一次的数据 */
static int load_logs(AppState *app, const char *path)
{
    int bad = 0;
    int rc;

    log_array_free(&app->logs);
    alert_array_free(&app->alerts);
    app->loaded = 0;
    app->detected = 0;
    app->bad_lines = 0;

    if (!log_array_init(&app->logs, 0)) {
        printf("内存不足，无法初始化日志数组\n");
        return 0;
    }

    rc = log_load_csv(path, &app->logs, &bad);
    if (rc != 0) {
        printf("加载失败: %s\n", path);
        if (rc == -1) {
            printf("原因: 文件打不开，检查路径是否正确\n");
        } else if (rc == -2) {
            printf("原因: 内存不足，只读到 %zu 条\n", app->logs.count);
        } else {
            printf("原因: 读取过程中出错\n");
        }
        log_array_free(&app->logs);
        return 0;
    }

    app->bad_lines = bad;
    app->loaded = 1;
    return 1;
}

/* 跑检测；成功返回 1。会先清掉上一次的告警 */
static int do_detect(AppState *app)
{
    alert_array_free(&app->alerts);
    app->detected = 0;

    if (!alert_array_init(&app->alerts, 0)) {
        printf("内存不足，无法初始化告警数组\n");
        return 0;
    }
    if (!detect_all(&app->logs, &app->cfg, &app->alerts)) {
        printf("检测失败: 内存不足，告警可能不完整\n");
        return 0;
    }
    app->detected = 1;
    return 1;
}

static void print_menu(void)
{
    printf("\n==== LogGuard 登录日志审计工具 ====\n");
    printf("1. 加载日志文件\n");
    printf("2. 设置检测参数\n");
    printf("3. 运行检测\n");
    printf("4. 查看统计\n");
    printf("5. 查看告警与 Top N\n");
    printf("6. 导出报告\n");
    printf("0. 退出\n");
}

static void menu_load(AppState *app)
{
    char path[PATH_LEN];
    int rc;

    printf("日志路径（直接回车用 %s）: ", app->cfg.input_path);
    fflush(stdout);

    rc = read_line(path, sizeof path);
    if (rc == 0) {
        printf("\n");
        return;
    }
    if (rc == 2) {
        printf("路径过长，已忽略\n");
        return;
    }

    str_trim(path);
    if (path[0] == '\0') {
        snprintf(path, sizeof path, "%s", app->cfg.input_path);
    }

    if (!load_logs(app, path)) {
        return;
    }

    snprintf(app->cfg.input_path, sizeof app->cfg.input_path, "%s", path);
    printf("加载成功: 共 %zu 条，坏行 %d 条\n",
           app->logs.count, app->bad_lines);
}

static void menu_set_params(AppState *app)
{
    char line[64];
    int value;

    printf("当前参数: 窗口 %d 秒 / 失败阈值 %d / 不同 IP 阈值 %d / Top %d\n",
           app->cfg.window_sec, app->cfg.fail_threshold,
           app->cfg.distinct_ip_threshold, app->cfg.top_n);
    printf("直接回车表示该项不修改。\n");

    printf("窗口秒数 (1-86400): ");
    fflush(stdout);
    if (read_line(line, sizeof line) == 0) {
        printf("\n");
        return;
    }
    str_trim(line);
    if (line[0] != '\0') {
        if (parse_int_range(line, 1, 86400, &value)) {
            app->cfg.window_sec = value;
            app->detected = 0;
        } else {
            printf("输入非法，窗口保持不变\n");
        }
    }

    printf("失败次数阈值 (1-1000): ");
    fflush(stdout);
    if (read_line(line, sizeof line) == 0) {
        printf("\n");
        return;
    }
    str_trim(line);
    if (line[0] != '\0') {
        if (parse_int_range(line, 1, 1000, &value)) {
            app->cfg.fail_threshold = value;
            app->detected = 0;
        } else {
            printf("输入非法，阈值保持不变\n");
        }
    }

    printf("不同 IP 数阈值 (1-1000): ");
    fflush(stdout);
    if (read_line(line, sizeof line) == 0) {
        printf("\n");
        return;
    }
    str_trim(line);
    if (line[0] != '\0') {
        if (parse_int_range(line, 1, 1000, &value)) {
            app->cfg.distinct_ip_threshold = value;
            app->detected = 0;
        } else {
            printf("输入非法，阈值保持不变\n");
        }
    }

    printf("Top N (1-1000): ");
    fflush(stdout);
    if (read_line(line, sizeof line) == 0) {
        printf("\n");
        return;
    }
    str_trim(line);
    if (line[0] != '\0') {
        if (parse_int_range(line, 1, 1000, &value)) {
            app->cfg.top_n = value;
            app->detected = 0;
        } else {
            printf("输入非法，Top N 保持不变\n");
        }
    }

    printf("修改后参数: 窗口 %d 秒 / 失败阈值 %d / 不同 IP 阈值 %d / Top %d\n",
           app->cfg.window_sec, app->cfg.fail_threshold,
           app->cfg.distinct_ip_threshold, app->cfg.top_n);
}

static void menu_detect(AppState *app)
{
    if (!app->loaded) {
        printf("请先加载日志文件（菜单 1）\n");
        return;
    }
    if (!do_detect(app)) {
        return;
    }
    printf("检测完成: 共 %zu 条告警\n", app->alerts.count);
}

static void menu_stats(AppState *app)
{
    if (!app->loaded) {
        printf("请先加载日志文件（菜单 1）\n");
        return;
    }
    report_print_stats(&app->logs);
    printf("坏行数     : %d\n", app->bad_lines);
}

static void menu_alerts(AppState *app)
{
    if (!app->loaded) {
        printf("请先加载日志文件（菜单 1）\n");
        return;
    }
    if (!app->detected) {
        printf("请先运行检测（菜单 3）\n");
        return;
    }

    report_print_alerts(&app->alerts);
    printf("\nTop %d 攻击源\n", app->cfg.top_n);
    report_print_top_ips(&app->logs, app->cfg.top_n);
}

static void menu_export(AppState *app)
{
    char path[PATH_LEN];
    int rc;

    if (!app->loaded) {
        printf("请先加载日志文件（菜单 1）\n");
        return;
    }
    if (!app->detected) {
        printf("请先运行检测（菜单 3）\n");
        return;
    }

    printf("报告路径（直接回车用 %s）: ", app->cfg.output_path);
    fflush(stdout);

    rc = read_line(path, sizeof path);
    if (rc == 0) {
        printf("\n");
        return;
    }
    if (rc == 2) {
        printf("路径过长，已忽略\n");
        return;
    }

    str_trim(path);
    if (path[0] == '\0') {
        snprintf(path, sizeof path, "%s", app->cfg.output_path);
    }

    if (!report_export(path, &app->logs, &app->alerts, &app->cfg)) {
        printf("导出失败，检查路径是否可写\n");
        return;
    }

    snprintf(app->cfg.output_path, sizeof app->cfg.output_path, "%s", path);
    printf("报告已导出: %s\n", path);
}

static void run_menu(AppState *app)
{
    char line[64];
    int choice;

    for (;;) {
        print_menu();
        printf("请选择: ");
        fflush(stdout);

        if (read_line(line, sizeof line) == 0) {
            printf("\n输入结束，退出\n");
            return;
        }

        str_trim(line);
        if (line[0] == '\0') {
            continue;
        }
        if (!parse_int_range(line, 0, 9, &choice)) {
            printf("无效选择，请输入 0 到 9 的数字\n");
            continue;
        }

        switch (choice) {
        case 1:
            menu_load(app);
            break;
        case 2:
            menu_set_params(app);
            break;
        case 3:
            menu_detect(app);
            break;
        case 4:
            menu_stats(app);
            break;
        case 5:
            menu_alerts(app);
            break;
        case 6:
            menu_export(app);
            break;
        case 0:
            printf("再见\n");
            return;
        default:
            printf("没有这个选项\n");
            break;
        }
    }
}

/* 批处理模式：加载 → 检测 → 打印 → 导出，返回进程退出码 */
static int run_batch(AppState *app)
{
    if (!load_logs(app, app->cfg.input_path)) {
        return 1;
    }
    printf("已加载 %zu 条日志，坏行 %d 条\n",
           app->logs.count, app->bad_lines);

    if (!do_detect(app)) {
        return 1;
    }

    report_print_stats(&app->logs);
    report_print_alerts(&app->alerts);
    report_print_top_ips(&app->logs, app->cfg.top_n);

    if (!report_export(app->cfg.output_path, &app->logs,
                       &app->alerts, &app->cfg)) {
        printf("导出失败: %s\n", app->cfg.output_path);
        return 1;
    }
    printf("报告已导出: %s\n", app->cfg.output_path);
    return 0;
}

int main(int argc, char **argv)
{
    AppState app;
    int has_input = 0;
    int parse_result;
    int exit_code = 0;
    #ifdef _WIN32
    /* Windows 控制台默认代码页是 936(GBK)，本程序输出 UTF-8，先切到 UTF-8 */
        SetConsoleOutputCP(CP_UTF8);
    #endif

    memset(&app, 0, sizeof app);
    config_default(&app.cfg);

    if (argc > 1) {
        parse_result = parse_args(argc, argv, &app.cfg, &has_input);
        if (parse_result == 1) {
            print_usage(argv[0]);
            return 0;
        }
        if (parse_result != 0) {
            print_usage(argv[0]);
            return 1;
        }
    }

    if (has_input) {
        exit_code = run_batch(&app);
    } else {
        run_menu(&app);
    }

    log_array_free(&app.logs);
    alert_array_free(&app.alerts);
    return exit_code;
}
