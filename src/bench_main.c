#include "bench.h"
#include <stdlib.h>

int main(void)
{
    return benchmark_run_all() ? EXIT_SUCCESS : EXIT_FAILURE;
}
