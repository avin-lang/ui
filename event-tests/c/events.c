#include "events.h"

/* The parts of SDL3's events that the pushed ones fill, laid out as SDL_events.h has them, so that the
   tests need no SDL headers. SDL reads 128 bytes. */
typedef struct {
  uint32_t type, reserved;
  uint64_t timestamp;
  uint32_t window, which;
  union {
    struct { float x, y; } wheel;
    struct { uint32_t state; float x, y; } motion;
    struct { int32_t scancode; uint32_t key; uint16_t mod, raw; bool down, repeat; } key;
    uint8_t room[104];
  } u;
} event;

_Static_assert(sizeof(event) == 128, "an SDL event is 128 bytes");

extern bool SDL_PushEvent(void *event);

enum { KEY_DOWN = 0x300, KEY_UP = 0x301, MOUSE_MOTION = 0x400, MOUSE_WHEEL = 0x403 };

bool push_wheel(double x, double y) {
  event e = {.type = MOUSE_WHEEL};
  e.u.wheel.x = (float)x;
  e.u.wheel.y = (float)y;
  return SDL_PushEvent(&e);
}

bool push_motion(double x, double y) {
  event e = {.type = MOUSE_MOTION};
  e.u.motion.x = (float)x;
  e.u.motion.y = (float)y;
  return SDL_PushEvent(&e);
}

bool push_key(int32_t scancode, int64_t key, bool down, bool repeat) {
  event e = {.type = down ? KEY_DOWN : KEY_UP};
  e.u.key.scancode = scancode;
  e.u.key.key = (uint32_t)key;
  e.u.key.down = down;
  e.u.key.repeat = repeat;
  return SDL_PushEvent(&e);
}
