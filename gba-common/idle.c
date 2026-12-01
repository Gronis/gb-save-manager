#include "idle.h"

void (*idle_function)(void) = NULL;

void idle_set(void (*function)(void)) {
    idle_function = function;
}
