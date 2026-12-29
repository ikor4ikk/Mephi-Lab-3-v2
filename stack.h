#ifndef STACK_H
#define STACK_H

#include <stdio.h>

typedef struct StackNode StackNode;

struct StackNode {
    int value;
    StackNode *next;
};

typedef struct {
    StackNode *top;
} Stack;

int stack_push(Stack *stack, int value);
int stack_pop(Stack *stack, int *value);
void stack_clear(Stack *stack);
void stack_reverse(Stack *stack);

/* Переносит узлы из from на вершину to, сохраняя их порядок. */
void stack_move(Stack *from, Stack *to);

/* Перед копированием destination должен быть пустым. При ошибке он остаётся пустым. */
int stack_copy(Stack *source, Stack *destination);
int stack_write(Stack *stack, FILE *file);

/* После любой из сортировок на вершине находится наименьший элемент. */
void stack_sort_insertion(Stack *stack);
void stack_sort_merge(Stack *stack);

#endif
