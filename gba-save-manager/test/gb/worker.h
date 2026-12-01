#ifndef TEST_GB_WORKER_H
#define TEST_GB_WORKER_H

#include <stdbool.h>

// gb-companion as the worker, from the sync to the end of the transfer.
// Returns false if it ended with a transfer error.
bool gb_worker_transfer(void);

#endif // TEST_GB_WORKER_H
