#include "benchmark.h"
#include "stack.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <windows.h>
#include <shellapi.h>

enum { REPORT_NAME_LENGTH = sizeof "YYYY-MM-DD_hh-mm-ss.txt" };
enum { INPUT_LINE_LIMIT = 4096 };

static int accept_input_line(char *line)


{
    if (strlen(line) <= INPUT_LINE_LIMIT || line[INPUT_LINE_LIMIT] == '\n') {
        return 1;
    }

    scanf("%*[^\n]");
    scanf("%*c");

    printf("Строка слишком длинная. Предел — %d байт.\n", INPUT_LINE_LIMIT);
    return 0;
}

static int is_space(char ch)
{
    return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == '\v' || ch == '\f';
}

static char *skip_space(char *text)
{
    while (is_space(*text)) {
        ++text;
    }
    return text;
}

static int read_int(char **cursor, int *value)
{
    char *first = skip_space(*cursor);
    char *end;

    errno = 0;
    long number = strtol(first, &end, 10);
    if (end == first || errno == ERANGE || number < INT_MIN || number > INT_MAX || (*end != '\0' && !is_space(*end))) {
        return 0;
    }

    *value = (int)number;
    *cursor = skip_space(end);
    return 1;
}

static int ask_int(char *input_hint, int *value)
{
    char line[INPUT_LINE_LIMIT + 2];
    while (1) {
        printf("%s", input_hint);
        if (fgets(line, sizeof line, stdin) == NULL) {
            return 0;
        }
        if (!accept_input_line(line)) {
            continue;
        }

        char *cursor = line;
        if (read_int(&cursor, value) && *cursor == '\0') {
            return 1;
        }
        printf("Введите одно целое число.\n");
    }
}

static int ask_initial_stack(Stack *stack)
{
    char *input_hint = "Начальный стек от вершины ко дну через пробел (Enter — пустой)\n> ";
    char line[INPUT_LINE_LIMIT + 2];
    while (1) {
        printf("%s", input_hint);
        if (fgets(line, sizeof line, stdin) == NULL) {
            return 0;
        }
        if (!accept_input_line(line)) {
            continue;
        }

        char *cursor = skip_space(line);
        while (*cursor != '\0') {
            int value;
            if (!read_int(&cursor, &value)) {
                break;
            }
            if (!stack_push(stack, value)) {
                printf("Не хватает памяти.\n");
                stack_clear(stack);
                return 0;
            }
        }
        if (*cursor == '\0') {
            stack_reverse(stack);
            return 1;
        }
        printf("Введите целые числа через пробел.\n");
        stack_clear(stack);
    }
}

static FILE *open_new_report(char name[REPORT_NAME_LENGTH])
{
    for (int attempt = 0; attempt < 3; ++attempt) {
        if (attempt > 0) {
            Sleep(1000);
        }

        time_t now = time(NULL);
        struct tm *local = localtime(&now);
        if (local == NULL || strftime(name, REPORT_NAME_LENGTH, "%Y-%m-%d_%H-%M-%S.txt", local) == 0) {
            return NULL;
        }

        FILE *existing = fopen(name, "r");
        if (existing == NULL) {
            return errno == ENOENT ? fopen(name, "w") : NULL;
        }
        fclose(existing);
    }
    return NULL;
}

static int write_report(FILE *file, Stack *original, Stack *sorted, SortTimes *times)
{
    double difference = times->insertion - times->merge;
    int ok = fputs("Порядок вывода — от вершины ко дну.\n\nИсходный стек\n", file) != EOF && stack_write(original, file) && fputs("\nОтсортированный стек\n", file) != EOF && stack_write(sorted, file) && fprintf(file, "\nПрямое включение: %.6f мс\nСлияние: %.6f мс\n\n", times->insertion * 1e3, times->merge * 1e3) >= 0;
    if (!ok) {
        return 0;
    }
    if (difference == 0.0) {
        return fputs("Замеренное время совпало. Разница: 0 мс.\n", file) != EOF;
    }
    return fprintf(file, "%s быстрее на %.6f мс.\n", difference > 0.0 ? "Слияние" : "Прямое включение", (difference > 0.0 ? difference : -difference) * 1e3) >= 0;
}

static int save_report(char name[REPORT_NAME_LENGTH], Stack *original, Stack *sorted, SortTimes *times)
{
    FILE *file = open_new_report(name);
    if (file == NULL) {
        return 0;
    }

    int ok = write_report(file, original, sorted, times);
    if (fclose(file) != 0 || !ok) {
        remove(name);
        return 0;
    }
    return 1;
}

static void print_stack(Stack *stack)
{
    StackNode *node = stack->top;
    if (node == NULL) {
        printf("(пусто)\n");
        return;
    }

    for (; node != NULL; node = node->next) {
        printf("%d%s", node->value, node->next ? " " : "\n");
    }
}

static void sort_and_report(Stack *stack)
{
    Stack insertion = {NULL};
    Stack merge = {NULL};
    SortTimes times;
    char name[REPORT_NAME_LENGTH];

    if (!stack_copy(stack, &insertion) || !stack_copy(stack, &merge)) {
        printf("Не хватает памяти для копирования стека.\n");
    } else if (!measure_sorts(&insertion, &merge, 0, &times)) {
        printf("Не удалось измерить время сортировки.\n");
    } else if (!save_report(name, stack, &merge, &times)) {
        printf("Не удалось записать отчёт.\n");
    } else {
        printf("Отчёт сохранён в %s\n", name);
        printf("Отсортированный стек от вершины ко дну\n");
        print_stack(&merge);
        stack_clear(stack);
        *stack = merge;
        merge.top = NULL;
    }

    stack_clear(&insertion);
    stack_clear(&merge);
}

static void stack_menu(void)
{
    Stack stack = {NULL};
    if (!ask_initial_stack(&stack)) {
        return;
    }

    int choice;
    int value;
    char *menu = "\n1. Push\n2. Pop\n3. Показать стек\n4. Выполнить обе сортировки\n0. Главное меню\n> ";

    while (ask_int(menu, &choice) && choice != 0) {
        switch (choice) {
        case 1:
            if (ask_int("Число\n> ", &value) && !stack_push(&stack, value)) {
                printf("Не хватает памяти.\n");
            }
            break;
        case 2:
            if (stack_pop(&stack, &value)) {
                printf("Снято с вершины: %d\n", value);
            } else {
                printf("Стек пуст.\n");
            }
            break;
        case 3:
            printf("Стек от вершины ко дну\n");
            print_stack(&stack);
            break;
        case 4:
            sort_and_report(&stack);
            break;
        default:
            printf("Такого пункта нет.\n");
        }
    }
    stack_clear(&stack);
}

static void benchmark_menu(void)
{
    printf("Замеряю время сортировок...\n");
    if (!benchmark_run()) {
        printf("Не удалось завершить замеры или записать данные.\n");
        return;
    }

    printf("Замеры сохранены в %s\n", BENCHMARK_RESULTS);
    if (system("python plot_benchmark.py " BENCHMARK_RESULTS " > NUL 2>&1") == 0) {
        printf("Графики сохранены в %s\n", BENCHMARK_PLOT);
    } else {
        printf("Не удалось построить графики. Проверьте Python и matplotlib.\n");
    }
}

static FILE *open_argument(int index)
{
    int argc;
    wchar_t **wide_argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (wide_argv == NULL) {
        return NULL;
    }
    FILE *file = index < argc ? _wfopen(wide_argv[index], L"r") : NULL;
    LocalFree(wide_argv);
    return file;
}

static int show_file(int argc, char **argv)
{
    int index;
    if (argc == 3 && strcmp(argv[1], "--file") == 0) {
        index = 2;
    } else if (argc == 2 && strncmp(argv[1], "--", 2) != 0) {
        index = 1;
    } else {
        printf("Использование: lab3 [--file] ИМЯ_ФАЙЛА\n");
        return EXIT_FAILURE;
    }

    FILE *file = open_argument(index);
    if (file == NULL) {
        printf("Не удалось открыть файл.\n");
        return EXIT_FAILURE;
    }

    char buffer[4096];
    size_t read_count;
    int ok = 1;
    while ((read_count = fread(buffer, 1, sizeof buffer, file)) != 0) {
        if (fwrite(buffer, 1, read_count, stdout) != read_count) {
            ok = 0;
            break;
        }
    }
    ok = ok && !ferror(file);
    if (fclose(file) != 0 || !ok) {
        printf("Не удалось вывести содержимое файла.\n");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

int main(int argc, char **argv)
{
    SetConsoleCP(65001);
    SetConsoleOutputCP(65001);

    int status = EXIT_SUCCESS;
    if (argc > 1) {
        status = show_file(argc, argv);
    } else {
        char *menu = "\n1. Работа со стеком\n2. Сравнение сортировок\n0. Выход\n> ";
        int choice;
        while (ask_int(menu, &choice) && choice != 0) {
            switch (choice) {
            case 1:
                stack_menu();
                break;
            case 2:
                benchmark_menu();
                break;
            default:
                printf("Такого пункта нет.\n");
            }
        }
    }

    return status;
}
