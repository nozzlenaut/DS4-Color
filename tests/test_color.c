#include "../source/color.h"
#include <assert.h>

int main(void)
{
    uint8_t rgb[3] = {1, 2, 3};

    /* Plain hex, mixed case, and text files from Windows or Linux. */
    assert(parse_color("FF0000", rgb));
    assert(rgb[0] == 255 && rgb[1] == 0 && rgb[2] == 0);
    assert(parse_color("#FF0000\r\n", rgb));
    assert(parse_color("00aBff\n", rgb));
    assert(rgb[0] == 0 && rgb[1] == 171 && rgb[2] == 255);

    /* Invalid input must not partially overwrite the last good color. */
    assert(!parse_color(NULL, rgb));
    assert(!parse_color("FF0000", NULL));
    assert(!parse_color("", rgb));
    assert(!parse_color("#F", rgb));
    assert(!parse_color("GG0000", rgb));
    assert(!parse_color("FF0000x", rgb));
    assert(!parse_color("FF0000\nextra", rgb));
    assert(rgb[0] == 0 && rgb[1] == 171 && rgb[2] == 255);

    return 0;
}
