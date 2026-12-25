#include "benchmark.h"

#include <stdlib.h>
#include <windows.h>

enum { TRIALS = 7 };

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

static int run_trial(FILE *inputs, size_t count, int trial, SortTimes *times)
{
    Stack insertion = {NULL};
    Stack merge = {NULL};

    int ok = random_stack(&insertion, count) && stack_copy(&insertion, &merge) && fprintf(inputs, "%zu %d ", count, trial + 1) >= 0 && stack_write(&insertion, inputs) && measure_sorts(&insertion, &merge, trial % 2 != 0, times);

    stack_clear(&insertion);
    stack_clear(&merge);
    return ok;
}

static int run_group(FILE *results, char *group, char *input_name, size_t *counts, size_t count_length)
{
    FILE *inputs = fopen(input_name, "w");
    if (inputs == NULL) {
        return 0;
    }

    int ok = fputs("# size trial values_from_top\n", inputs) != EOF;
    for (size_t index = 0; ok && index < count_length; ++index) {
        SortTimes total = {0.0, 0.0};
        for (int trial = 0; trial < TRIALS; ++trial) {
            SortTimes times;
            if (!run_trial(inputs, counts[index], trial, &times)) {
                ok = 0;
                break;
            }
            total.insertion += times.insertion;
            total.merge += times.merge;
        }
        if (ok) {
            ok = total.insertion > 0.0 && total.merge > 0.0 && fprintf(results, "%s %zu %.12g %.12g\n", group, counts[index], total.insertion / TRIALS, total.merge / TRIALS) >= 0;
        }
    }

    return fclose(inputs) == 0 && ok;
}

int benchmark_run(void)
{
    static size_t small[] = {16, 24, 40, 64, 112, 256, 512};
    static size_t large[] = {1000, 2000, 3000, 5000, 8000, 12000, 16000};

    FILE *results = fopen(BENCHMARK_RESULTS, "w");
    if (results == NULL) {
        return 0;
    }

    unsigned seed = random_seed();
    srand(seed);

    int ok = fprintf(results, "# seed %u; mean of %d trials per size\n", seed, TRIALS) >= 0 && fputs("group size insertion_seconds merge_seconds\n", results) != EOF && run_group(results, "small", "benchmark_small_inputs.txt", small, sizeof small / sizeof *small) && run_group(results, "large", "benchmark_large_inputs.txt", large, sizeof large / sizeof *large);
    return fclose(results) == 0 && ok;
}
