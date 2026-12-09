// main/home_nav.h -- Cursor for the home screen's app list (pure logic, host-tested).
//
// The list clamps at both ends instead of wrapping: on a three-button device a
// wrapping list feels like UP and DOWN are swapped.
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t selected;
    uint8_t count;
} home_nav_t;

static inline void home_nav_init(home_nav_t *n, uint8_t count) {
    n->selected = 0;
    n->count = count;
}

// dir > 0 moves up the list (towards row 0), dir < 0 moves down.
// Returns true when the selection changed.
static inline bool home_nav_move(home_nav_t *n, int dir) {
    const uint8_t before = n->selected;
    if (dir > 0 && n->selected > 0) n->selected--;
    if (dir < 0 && n->selected + 1 < n->count) n->selected++;
    return n->selected != before;
}
