#include "package/counter.h"

int main(void) {
    return counter_next(counter_get()) != 1;
}
