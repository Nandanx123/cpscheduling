#include "server.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    unsigned long port = 8080;
    if (argc > 1) { char *end = NULL; port = strtoul(argv[1], &end, 10); if (!end || *end || port < 1024 || port > 65535) { fprintf(stderr, "Port must be 1024-65535.\n"); return 2; } }
    printf("SchedulX backend listening at http://127.0.0.1:%lu\n", port);
    return server_run((unsigned short)port, "frontend");
}
