#include <stdbool.h>
#include <stdint.h>

/* Push onto SDL's queue a turn of the wheel, `x` steps to the right and `y` away from the user. */
bool push_wheel(double x, double y);

/* Push the pointer moving to `x`, `y`, in points. */
bool push_motion(double x, double y);

/* Push a key going down or up, told again by the system where `repeat` says so. */
bool push_key(int32_t scancode, int64_t key, bool down, bool repeat);
