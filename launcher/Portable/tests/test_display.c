/* Pure layout checks. No HWNDs or display mode changes. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#define TA_GEOMETRY_ONLY 1
#include "../../../src/display.h"

static void check_rect(RECT area, int width, int height, int enlarge, RECT expected)
{
    RECT r = ta_fit(area, width, height, enlarge);
    if (r.left != expected.left || r.top != expected.top ||
        r.right != expected.right || r.bottom != expected.bottom) {
        fprintf(stderr, "Expected {%ld,%ld,%ld,%ld}, got {%ld,%ld,%ld,%ld}\n",
                expected.left, expected.top, expected.right, expected.bottom,
                r.left, r.top, r.right, r.bottom);
        exit(1);
    }
}

int main(void)
{
    assert(strcmp(TA_GAME_TITLE, "Lord of the Rings: The Third Age") == 0);
    assert(TA_OUTPUT_W == 1920 && TA_OUTPUT_H == 1080);
    assert(ta_mode(NULL) == TA_WINDOWED);
    assert(ta_mode("") == TA_WINDOWED);
    assert(ta_mode("windowed") == TA_WINDOWED);
    assert(ta_mode("borderless") == TA_BORDERLESS);
    assert(ta_mode("fullscreen") == TA_FULLSCREEN);
    assert(ta_mode("fullscreen-extra") == TA_WINDOWED);
    assert(ta_mode("unrecognized") == TA_WINDOWED);

    /* Windowed output fits the available desktop, capped at 1080p. */
    RECT hd = {0, 0, 1920, 1080};
    RECT smaller = {0, 0, 1280, 720};
    check_rect(hd, 1920, 1080, 0, hd);
    check_rect(smaller, 1920, 1080, 0, smaller);
    check_rect((RECT){0, 0, 3840, 2160}, 1920, 1080, 0, (RECT){960, 540, 2880, 1620});
    check_rect((RECT){-2560, -360, 0, 1080}, 1920, 1080, 0, (RECT){-2240, -180, -320, 900});
    check_rect((RECT){0, 0, 1920, 1035}, 1920, 1080, 0, (RECT){40, 0, 1880, 1035});

    /* Guest output is always 4:3, centered on primary and secondary displays. */
    check_rect(hd, 640, 480, 1, (RECT){240, 0, 1680, 1080});
    check_rect((RECT){-1920, 0, 0, 1080}, 640, 480, 1, (RECT){-1680, 0, -240, 1080});
    check_rect((RECT){0, 0, 3440, 1440}, 640, 480, 1, (RECT){760, 0, 2680, 1440});
    check_rect((RECT){0, 0, 1080, 1920}, 640, 480, 1, (RECT){0, 555, 1080, 1365});
    check_rect((RECT){0, 0, 320, 240}, 640, 480, 1, (RECT){0, 0, 320, 240});

    /* Resizing to an odd number of pixels can leave one unequal margin. */
    RECT odd = ta_fit((RECT){0, 0, 1919, 1080}, 640, 480, 1);
    assert(odd.top == 0 && odd.bottom == 1080 && odd.right - odd.left == 1440);
    assert(labs(odd.left - (1919 - odd.right)) == 1);
    /* A minimized or empty client surface must never lead to division by zero. */
    check_rect((RECT){30, 50, 30, 50}, 640, 480, 1, (RECT){30, 50, 30, 50});
    check_rect(hd, 0, 480, 1, (RECT){0, 0, 0, 0});
    check_rect(hd, 640, 0, 1, (RECT){0, 0, 0, 0});
    puts("PASS game title, 1080p target, 7 mode cases, 14 display layouts");
    return 0;
}
