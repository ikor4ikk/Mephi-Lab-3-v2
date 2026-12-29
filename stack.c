#include "stack.h"

#include <stdlib.h>

struct StackNode {
    int value;
    StackNode *next;
};

static void push_node(Stack *stack, StackNode *node)
{
    node->next = stack->top;
    stack->top = node;
}

static StackNode *pop_node(Stack *stack)
{
    StackNode *node = stack->top;
    if (node != NULL) {
        stack->top = node->next;
    }
    return node;
}

int stack_push(Stack *stack, int value)
{
    StackNode *node = malloc(sizeof *node);
    if (node == NULL) {
        return 0;
    }

    node->value = value;
    push_node(stack, node);
    return 1;
}

int stack_pop(Stack *stack, int *value)
{
    StackNode *node = pop_node(stack);
    if (node == NULL) {
        return 0;
    }

    if (value != NULL) {
        *value = node->value;
    }
    free(node);
    return 1;
}

void stack_clear(Stack *stack)
{
    while (stack_pop(stack, NULL)) {}
}

static void move_all(Stack *from, Stack *to)
{
    StackNode *node;
    while ((node = pop_node(from)) != NULL) {
        push_node(to, node);
    }
}

void stack_move(Stack *from, Stack *to)
{
    Stack reversed = {NULL};
    move_all(from, &reversed);
    move_all(&reversed, to);
}

void stack_reverse(Stack *stack)
{
    Stack reversed = {NULL};
    move_all(stack, &reversed);
    stack_move(&reversed, stack);
}

int stack_copy(Stack *source, Stack *destination)
{
    Stack reversed = {NULL};
    move_all(source, &reversed);

    StackNode *node;
    while ((node = pop_node(&reversed)) != NULL) {
        push_node(source, node);
        if (!stack_push(destination, node->value)) {
            move_all(&reversed, source);
            stack_clear(destination);
            return 0;
        }
    }
    return 1;
}

int stack_write(Stack *stack, FILE *file)
{
    StackNode *node = pop_node(stack);
    if (node == NULL) {
        return fputs("(пусто)\n", file) != EOF;
    }

    Stack saved = {NULL};
    int ok = fprintf(file, "%d", node->value) >= 0;
    push_node(&saved, node);

    while (ok && (node = pop_node(stack)) != NULL) {
        ok = fprintf(file, " %d", node->value) >= 0;
        push_node(&saved, node);
    }
    move_all(&saved, stack);
    return ok && fputc('\n', file) != EOF;
}

void stack_sort_insertion(Stack *stack)
{
    Stack ordered = {NULL};
    StackNode *current;

    /* Во время вставок на вершине вспомогательного стека находится наибольший элемент. */
    while ((current = pop_node(stack)) != NULL) {
        StackNode *previous;
        while ((previous = pop_node(&ordered)) != NULL) {
            if (previous->value <= current->value) {
                push_node(&ordered, previous);
                break;
            }
            push_node(stack, previous);
        }
        push_node(&ordered, current);
    }
    move_all(&ordered, stack);
}

static void merge_stacks(Stack *left, Stack *right, Stack *result)
{
    Stack reversed = {NULL};
    StackNode *a = pop_node(left);
    StackNode *b = pop_node(right);

    while (a != NULL && b != NULL) {
        if (a->value <= b->value) {
            push_node(&reversed, a);
            a = pop_node(left);
        } else {
            push_node(&reversed, b);
            b = pop_node(right);
        }
    }

    if (a != NULL) {
        push_node(&reversed, a);
        move_all(left, &reversed);
    }
    if (b != NULL) {
        push_node(&reversed, b);
        move_all(right, &reversed);
    }
    move_all(&reversed, result);
}

void stack_sort_merge(Stack *stack)
{
    StackNode *first = pop_node(stack);
    if (first == NULL) {
        return;
    }

    StackNode *second = pop_node(stack);
    if (second == NULL) {
        push_node(stack, first);
        return;
    }

    Stack left = {NULL};
    Stack right = {NULL};

    /* Чередуем стеки, чтобы разделить узлы почти поровну без подсчёта элементов. */
    do {
        push_node(&left, first);
        if (second != NULL) {
            push_node(&right, second);
        }
        first = pop_node(stack);
        second = pop_node(stack);
    } while (first != NULL);

    stack_sort_merge(&left);
    stack_sort_merge(&right);
    merge_stacks(&left, &right, stack);
}
