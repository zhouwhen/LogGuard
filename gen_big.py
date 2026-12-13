#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
生成 LogGuard 用的大规模测试日志。

为什么单独给脚本而不提交数据文件：
data/big.log 有 4.2MB，塞进 git 会让仓库越来越臃肿，所以 .gitignore 里把它排除了。
助教或你自己换台机器时，用这个脚本重新生成一份即可，规模、账号数、IP 数、
失败比例都可以按参数调。

用法（在 LogGuard 目录下）：
    python gen_big.py > data/big.log              # 默认 10 万行
    python gen_big.py 1000000 > data/million.log  # 100 万行
    python gen_big.py 100000 --users 500 --ips 800 > data/big.log

注意：每次重新生成的数据是随机的新数据，统计结果（告警条数、失败率）
会和报告 3.6 节记录的数值不完全一致，但量级相同。报告里的数字来自
data/big.log 那一份实测数据，复现性能请直接用那份文件。
"""

import random
import sys
import datetime

DEFAULT_ROWS = 100000
DEFAULT_USERS = 199
DEFAULT_IPS = 236
FAIL_RATIO = 0.80        # 失败记录占比，贴近真实环境的暴力破解场景
START = datetime.datetime(2026, 12, 1, 0, 0, 0)


def main():
    rows = int(sys.argv[1]) if len(sys.argv) > 1 else DEFAULT_ROWS
    users_n = DEFAULT_USERS
    ips_n = DEFAULT_IPS
    args = sys.argv[2:]
    for i in range(0, len(args) - 1, 2):
        if args[i] == "--users":
            users_n = int(args[i + 1])
        elif args[i] == "--ips":
            ips_n = int(args[i + 1])

    rnd = random.Random(20261211)   # 固定种子，同一参数生成同一份数据

    users = ["user%03d" % i for i in range(1, users_n + 1)]
    ips = []
    for _ in range(ips_n):
        first = rnd.choice([10, 172, 192, 203, 218])
        ips.append("%d.%d.%d.%d" % (first, rnd.randint(0, 255),
                                    rnd.randint(0, 255), rnd.randint(1, 254)))

    out = sys.stdout
    for i in range(rows):
        # 时间单调递增，平均间隔 2 秒，便于形成密集的窗口
        t = START + datetime.timedelta(seconds=i * 2 + rnd.randint(0, 1))
        user = rnd.choice(users)
        ip = rnd.choice(ips)
        result = "FAIL" if rnd.random() < FAIL_RATIO else "SUCCESS"
        out.write("%s,%s,%s,%s\n" % (t.strftime("%Y-%m-%d %H:%M:%S"), user, ip, result))


if __name__ == "__main__":
    main()
