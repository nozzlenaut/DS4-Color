#pragma once

#include <stddef.h>
#include <stdint.h>

/* Convert one hexadecimal character to a number, or -1 if it is invalid.
 * Kept independent of the PS4 SDK so it can be tested on a regular PC. */
static inline int hex_digit(char digit)
{
    if (digit >= '0' && digit <= '9')
        return digit - '0';
    if (digit >= 'a' && digit <= 'f')
        return digit - 'a' + 10;
    if (digit >= 'A' && digit <= 'F')
        return digit - 'A' + 10;
    return -1;
}

/* Accept RRGGBB or #RRGGBB, with an optional Windows or Unix line ending.
 * Each pair of digits gives one channel (0-255). Parse into a temporary
 * array so bad input never partially changes the caller's color. */
static inline int parse_color(const char *text, uint8_t rgb[3])
{
    uint8_t parsed[3];

    if (!text || !rgb)
        return 0;
    if (*text == '#')
        ++text;

    for (size_t channel = 0; channel < 3; ++channel) {
        int high = hex_digit(*text);
        if (high < 0)
            return 0;
        ++text;

        int low = hex_digit(*text);
        if (low < 0)
            return 0;
        ++text;

        parsed[channel] = (uint8_t)(high * 16 + low);
    }

    if (*text == '\r')
        ++text;
    if (*text == '\n')
        ++text;
    if (*text)
        return 0;

    for (size_t channel = 0; channel < 3; ++channel)
        rgb[channel] = parsed[channel];

    return 1;
}
