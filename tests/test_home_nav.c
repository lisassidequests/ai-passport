// Host test for main/home_nav.h: the home screen list clamps and never wraps.
#include <assert.h>
#include <stdio.h>

#include "home_nav.h"

int main(void) {
    home_nav_t n;

    home_nav_init(&n, 1);                 // a single app: nothing moves
    assert(!home_nav_move(&n, 1));
    assert(!home_nav_move(&n, -1));
    assert(n.selected == 0);

    home_nav_init(&n, 3);
    assert(!home_nav_move(&n, 1));        // UP at the top stays put
    assert(home_nav_move(&n, -1) && n.selected == 1);
    assert(home_nav_move(&n, -1) && n.selected == 2);
    assert(!home_nav_move(&n, -1));       // DOWN at the bottom stays put
    assert(n.selected == 2);
    assert(home_nav_move(&n, 1) && n.selected == 1);

    printf("test_home_nav: PASS\n");
    return 0;
}
