#include "benchmark.h"

#include <stdlib.h>
#include <windows.h>

enum { TRIALS = 10 };

static double monotonic_seconds(void)
{
    static LARGE_INTEGER frequency;
    LARGE_INTEGER counter;
    if ((frequency.QuadPart == 0 && !QueryPerformanceFrequency(&frequency)) || !QueryPerformanceCounter(&counter)) {
        return -1.0;
    }
    return (double)counter.QuadPart / (double)frequency.QuadPart;
}

static unsigned random_seed(void)
{
    FILETIME now;
    LARGE_INTEGER counter = {0};
    GetSystemTimeAsFileTime(&now);
    QueryPerformanceCounter(&counter);
    return (unsigned)(now.dwHighDateTime ^ now.dwLowDateTime ^ counter.LowPart ^ GetCurrentProcessId());
}

static int measure_sort(Stack *stack, void (*sort)(Stack *), double *seconds)
{
    double start = monotonic_seconds();
    if (start < 0.0) {
        return 0;
    }
    sort(stack);
    double end = monotonic_seconds();
    if (end < start) {
        return 0;
    }
    *seconds = end - start;
    return 1;
}

int measure_sorts(Stack *insertion, Stack *merge, int merge_first, SortTimes *times)
{
    if (merge_first) {
        return measure_sort(merge, stack_sort_merge, &times->merge) && measure_sort(insertion, stack_sort_insertion, &times->insertion);
    }
    return measure_sort(insertion, stack_sort_insertion, &times->insertion) && measure_sort(merge, stack_sort_merge, &times->merge);
}

static int random_stack(Stack *stack, size_t count)
{
    for (size_t remaining = count; remaining > 0; --remaining) {
        if (!stack_push(stack, rand() % 20001 - 10000)) {
            return 0;
        }
    }
    return 1;
}

static int run_trial(FILE *inputs, unsigned count, int trial, SortTimes *times)
{
    Stack insertion = {NULL};
    Stack merge = {NULL};

    int ok = random_stack(&insertion, count) && stack_copy(&insertion, &merge) && fprintf(inputs, "%u %d ", count, trial + 1) >= 0 && stack_write(&insertion, inputs) && measure_sorts(&insertion, &merge, trial % 2 != 0, times);

    stack_clear(&insertion);
    stack_clear(&merge);
    return ok;
}

static int run_group(FILE *results, char *group, char *input_name, unsigned first, unsigned last, unsigned step)
{
    FILE *inputs = fopen(input_name, "w");
    if (inputs == NULL) {
        return 0;
    }

    int ok = fputs("# size trial values_from_top\n", inputs) != EOF;
    for (unsigned count = first; ok && count <= last; count += step) {
        for (int trial = 0; trial < TRIALS; ++trial) {
            SortTimes times;
            if (!run_trial(inputs, count, trial, &times) || fprintf(results, "%s %u %d %.17g %.17g\n", group, count, trial + 1, times.insertion, times.merge) < 0) {
                ok = 0;
                break;
            }
        }
    }

    return fclose(inputs) == 0 && ok;
}

int benchmark_run(void)
{
    FILE *results = fopen(BENCHMARK_RESULTS, "w");
    if (results == NULL) {
        return 0;
    }

    unsigned seed = random_seed();
    srand(seed);

    int ok = fprintf(results, "# seed %u; %d trials per size\n", seed, TRIALS) >= 0 && fputs("group size trial insertion_seconds merge_seconds\n", results) != EOF && run_group(results, "small", "benchmark_small_inputs.txt", 5, 100, 5) && run_group(results, "large", "benchmark_large_inputs.txt", 1000, 15000, 1000);
    return fclose(results) == 0 && ok;
}
