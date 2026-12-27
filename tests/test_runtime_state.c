#include <stdio.h>
#include "runtime_state.h"

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <path> <data>\n",
                argv[0]);
        return 2;
    }

    if (runtime_state_write(argv[1], argv[2]) < 0) {
        perror("runtime_state_write");
        return 1;
    }

    return 0;
}
