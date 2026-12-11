#ifndef UTIL_H
#define UTIL_H

#include <stddef.h>
#include <time.h>

/*大小写不敏感去比较，相等返回1，不相等0*/
int str_ieq(const char *a, const char *b);

/*去掉首尾空白字符*/
void str_trim(char *s);

/*解析YYYY-MM-DD HH:MM:SS，成功返回1*/
int parse_time(const char *s, time_t *out);

/*把时间都写成YYYY-MM-DD HH:MM:SS*/
void format_time(time_t t, char *buf, size_t size);

/*校验IPv4点分十进制，合法返回1*/
int is_valid_ipv4(const char *s);

/*解析[min, max]范围内的整数，成功返回1 */
int parse_int_range(const char *s, int min, int max, int *out);

/*从stdin读一行，返回值0=失败，1=正常，2=行过长（已丢弃剩余字符）
*/
int read_line(char *buf, size_t size);

#endif /*UTIL_H*/
