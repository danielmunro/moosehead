#pragma once

#include <stdbool.h>

/*
 * String manipulation functions.
 */
char *str_dup(const char *str);
void free_string(char *str);
void string_to_lower(char *str);
bool str_cmp(const char *astr, const char *bstr);
bool str_prefix(const char *astr, const char *bstr);
bool str_infix(const char *astr, const char *bstr);
bool str_suffix(const char *astr, const char *bstr);
char *capitalize(const char *str);