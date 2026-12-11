#include "util.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int str_ieq(const char *a, const char *b)
{
    if (a == NULL || b == NULL) {
        return 0;
    }
    while (*a != '\0' && *b != '\0') {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return 0;
        }
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

void str_trim(char *s)
{
    if (s == NULL) {
        return;
    }

    char *start = s;
    while (*start != '\0' && isspace((unsigned char)*start)) {
        ++start;
    }
    if (start != s) {
        memmove(s, start, strlen(start) + 1);
    }

    size_t n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1])) {
        s[--n] = '\0';
    }
}

int parse_time(const char *s, time_t *out)
{
    int year, month, day, hour, minute, second;

    if (s == NULL || out == NULL) {
        return 0;
    }
    if (sscanf(s, "%d-%d-%d %d:%d:%d",
               &year, &month, &day, &hour, &minute, &second) != 6) {
        return 0;
    }
    if (year < 1970 || year > 2100 ||
        month < 1 || month > 12 ||
        day < 1 || day > 31 ||
        hour < 0 || hour > 23 ||
        minute < 0 || minute > 59 ||
        second < 0 || second > 59) {
        return 0;
    }

    struct tm tm_value;
    memset(&tm_value, 0, sizeof tm_value);
    tm_value.tm_year = year - 1900;
    tm_value.tm_mon = month - 1;
    tm_value.tm_mday = day;
    tm_value.tm_hour = hour;
    tm_value.tm_min = minute;
    tm_value.tm_sec = second;
    tm_value.tm_isdst = -1;

    time_t t = mktime(&tm_value);
    if (t == (time_t)-1) {
        return 0;
    }

    /*mktime把2月30日之类的日期修掉，拒绝非法规整*/
    if (tm_value.tm_year != year - 1900 ||
        tm_value.tm_mon != month - 1 ||
        tm_value.tm_mday != day) {
        return 0;
    }

    *out = t;
    return 1;
}

void format_time(time_t t, char *buf, size_t size)
{
    struct tm *tm_ptr;

    if (buf == NULL || size == 0) {
        return;
    }

    tm_ptr = localtime(&t);
    if (tm_ptr == NULL) {
        snprintf(buf, size, "?");
        return;
    }
    if (strftime(buf, size, "%Y-%m-%d %H:%M:%S", tm_ptr) == 0) {
        snprintf(buf, size, "?");
    }
}

int is_valid_ipv4(const char *s)
{
    int parts = 0;
    int value = 0;
    int digits = 0;

    if (s == NULL || *s == '\0') {
        return 0;
    }

    for (const char *p = s;; ++p) {
        if (isdigit((unsigned char)*p)) {
            value = value * 10 + (*p - '0');
            if (value > 255) {
                return 0;
            }
            ++digits;
            if (digits > 3) {
                return 0;
            }
        } else if (*p == '.') {
            if (digits == 0) {
                return 0;
            }
            ++parts;
            if (parts > 3) {
                return 0;
            }
            value = 0;
            digits = 0;
        } else if (*p == '\0') {
            if (digits == 0) {
                return 0;
            }
            return parts == 3;
        } else {
            return 0;
        }
    }
}

int parse_int_range(const char *s, int min, int max, int *out)
{
    char *end = NULL;
    long value;

    if (s == NULL || *s == '\0' || out == NULL) {
        return 0;
    }

    errno = 0;
    value = strtol(s, &end, 10);
    if (errno != 0 || end == s) {
        return 0;
    }
    while (*end != '\0' && isspace((unsigned char)*end)) {
        ++end;
    }
    if (*end != '\0') {
        return 0;
    }
    if (value < min || value > max) {
        return 0;
    }

    *out = (int)value;
    return 1;
}

int read_line(char *buf, size_t size)
{
    if (buf == NULL || size == 0) {
        return 0;
    }
    if (fgets(buf, (int)size, stdin) == NULL) {
        return 0;
    }

    size_t n = strlen(buf);
    if (n > 0 && buf[n - 1] == '\n') {
        buf[n - 1] = '\0';
        return 1;
    }

    /*没换行：要么行过长，要么文件结束*/
    int ch;
    int too_long = 0;
    while ((ch = getchar()) != '\n' && ch != EOF) {
        too_long = 1;
    }
    return too_long ? 2 : 1;
}
