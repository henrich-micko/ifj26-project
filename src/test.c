#include "test.h"

void print_test_message(void) {
    fprintf(stderr, "test\n");
}

int main(void) {
    print_test_message();
    return 0;
}