/* For the test build: the wall clock stands still at $WX_NOW, so that two pictures can be compared */
#include <stdlib.h>
#include <time.h>
static time_t fixed_time(time_t *t) {
    (void)t;
    return (time_t)atoll(getenv("WX_NOW"));
}
#define time fixed_time
