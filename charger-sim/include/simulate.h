#ifndef SIMULATE_H
#define SIMULATE_H

/*
 * 场景模拟：按时间轴把一次充电流程"演"一遍，
 * 并在关键点做断言检查（这就是"测试"的部分）。
 *
 * 返回 0 表示场景 PASS，1 表示 FAIL，2 表示参数错误。
 */
int  sim_run(const char *scenario);

/* 列出所有可用场景 */
void sim_list_scenarios(void);

#endif /* SIMULATE_H */
