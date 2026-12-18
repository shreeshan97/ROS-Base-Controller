#include "self_test/self_test.h"

void app_main(void)
{
    /* Self-test CLI now; future micro-ROS node can hook in here (or be
     * selected via Kconfig). */
    self_test_start_cli();
}
