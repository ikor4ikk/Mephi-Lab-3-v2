#ifndef BENCHMARK_H
#define BENCHMARK_H

#include "stack.h"

#define BENCHMARK_RESULTS "benchmark.txt"
#define BENCHMARK_PLOT "benchmark.png"

typedef struct {
    double insertion;
    double merge;
} SortTimes;

/* Сортируем два стека с одинаковыми данными и записываем время каждой сортировки в секундах. */
int measure_sorts(Stack *insertion, Stack *merge, int merge_first, SortTimes *times);
int benchmark_run(void);

#endif
