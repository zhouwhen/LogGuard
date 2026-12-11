#include "log.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"

int log_array_init(LogArray *arr, size_t cap)
{
    if (arr == NULL) {
        return 0;
    }

    arr->count = 0;
    arr->capacity = (cap == 0) ? 16 : cap;
    arr->items = (LogEntry *)malloc(arr->capacity * sizeof *arr->items);
    if (arr->items == NULL) {
        arr->capacity = 0;
        return 0;
    }
    return 1;
}

int log_array_push(LogArray *arr, const LogEntry *entry)
{
    if (arr == NULL || entry == NULL) {
        return 0;
    }

    if (arr->count == arr->capacity) {
        size_t new_capacity = (arr->capacity == 0) ? 16 : arr->capacity * 2;
        if (new_capacity < arr->capacity ||
            new_capacity > SIZE_MAX / sizeof *arr->items) {
            return 0;
        }

        LogEntry *tmp = (LogEntry *)realloc(arr->items,
                                            new_capacity * sizeof *tmp);
        if (tmp == NULL) {
            return 0;
        }
        arr->items = tmp;
        arr->capacity = new_capacity;
    }

    arr->items[arr->count++] = *entry;
    return 1;
}

void log_array_free(LogArray *arr)
{
    if (arr == NULL) {
        return;
    }
    free(arr->items);
    arr->items = NULL;
    arr->count = 0;
    arr->capacity = 0;
}

int log_load_csv(const char *path, LogArray *out, int *bad_lines)
{
    char line[1024];

    if (path == NULL || out == NULL) {
        return -1;
    }

    FILE *fp = fopen(path, "r");
    if (fp == NULL) {
        return -1;
    }
    if (bad_lines != NULL) {
        *bad_lines = 0;
    }

    int result = 0;
    int first_line = 1;
    while (fgets(line, sizeof line, fp) != NULL) {
        if (first_line) {
            first_line = 0;
            unsigned char *u = (unsigned char *)line;
            if (strlen(line) >= 3 &&
                u[0] == 0xEF && u[1] == 0xBB && u[2] == 0xBF) {
                memmove(line, line + 3, strlen(line + 3) + 1);
            }
        }

        size_t n = strlen(line);

        /* 行过长：丢弃剩余字符并记一条坏行 */
        if (n > 0 && line[n - 1] != '\n' && !feof(fp)) {
            int ch;
            while ((ch = fgetc(fp)) != '\n' && ch != EOF) {
                /* 丢弃 */
            }
            if (bad_lines != NULL) {
                ++(*bad_lines);
            }
            continue;
        }

        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) {
            line[--n] = '\0';
        }
        str_trim(line);

        if (line[0] == '\0' || line[0] == '#') {
            continue;
        }

        char time_buf[20];
        char user[USER_LEN];
        char ip[IP_LEN];
        char result_buf[16];

        if (sscanf(line, "%19[^,],%31[^,],%45[^,],%15[^\n]",
                   time_buf, user, ip, result_buf) != 4) {
            if (bad_lines != NULL) {
                ++(*bad_lines);
            }
            continue;
        }

        str_trim(time_buf);
        str_trim(user);
        str_trim(ip);
        str_trim(result_buf);

        time_t ts;
        int is_success = str_ieq(result_buf, "SUCCESS");
        int is_fail = str_ieq(result_buf, "FAIL");

        if (!parse_time(time_buf, &ts) ||
            !is_valid_ipv4(ip) ||
            (!is_success && !is_fail)) {
            if (bad_lines != NULL) {
                ++(*bad_lines);
            }
            continue;
        }

        LogEntry entry;
        memset(&entry, 0, sizeof entry);
        entry.ts = ts;
        snprintf(entry.user, sizeof entry.user, "%s", user);
        snprintf(entry.ip, sizeof entry.ip, "%s", ip);
        entry.success = is_success ? 1 : 0;

        if (!log_array_push(out, &entry)) {
            result = -2;
            break;
        }
    }

    if (result == 0 && ferror(fp)) {
        result = -3;
    }
    if (fclose(fp) != 0 && result == 0) {
        result = -3;
    }
    return result;
}
