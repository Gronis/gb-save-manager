#include "text.h"

char *text_dec(char *text, uint32_t value) {
    // Digits from the last one, then moved to the start
    char digits[TEXT_DEC_LENGTH - 1];
    int count = 0;
    do {
        digits[count++] = '0' + value % 10;
        value /= 10;
    } while (value != 0);
    while (count > 0) {
        *text++ = digits[--count];
    }
    *text = 0;
    return text;
}

char *text_hex(char *text, uint32_t value, int digits) {
    if (digits < 1) digits = 1;
    if (digits > 8) digits = 8;
    for (int i = digits - 1; i >= 0; --i, value >>= 4) {
        text[i] = "0123456789ABCDEF"[value & 0xF];
    }
    text[digits] = 0;
    return &text[digits];
}

char *text_size(char *text, uint32_t size) {
    if (size >= 1024) {
        return text_copy(text_dec(text, size / 1024), " kB");
    }
    return text_copy(text_dec(text, size), " B");
}

char *text_copy(char *text, const char *other) {
    while (*other != 0) {
        *text++ = *other++;
    }
    *text = 0;
    return text;
}
