#ifndef K_STRING_H
#define K_STRING_H

#include <stddef.h>
#include <stdint.h>

// Return the length of a null-terminated string (0 if str is NULL).
uint32_t k_strlen(const char *str);

// Compare two strings; 0 if equal, else difference of first mismatched byte.
uint32_t k_strcmp(const char *s1, const char *s2);

// Copy a null-terminated string into dest; returns dest.
char *k_strcpy(char *dest, const char *src);

// Null out a fixed-size char buffer.
void clear_string(char str[], size_t size);

#endif
