/***************************************************************************
 *  Original Diku Mud copyright (C) 1990, 1991 by Sebastian Hammer,        *
 *  Michael Seifert, Hans Henrik St{rfeldt, Tom Madsen, and Katja Nyboe.   *
 *                                                                         *
 *  Merc Diku Mud improvments copyright (C) 1992, 1993 by Michael          *
 *  Chastain, Michael Quan, and Mitchell Tse.                              *
 *                                                                         *
 *  In order to use any part of this Merc Diku Mud, you must comply with   *
 *  both the original Diku license in 'license.doc' as well the Merc       *
 *  license in 'license.txt'.  In particular, you may not remove either of *
 *  these copyright notices.                                               *
 *                                                                         *
 *  Much time and thought has gone into this software and you are          *
 *  benefitting.  We hope that you share your changes too.  What goes      *
 *  around, comes around.                                                  *
 ***************************************************************************/

#include <strings.h>
#include <string.h>

#include "types.h"
#include "util.h"
#include "db.h"
#include "string_util.h"

void string_to_lower(char *str) {
    for (int i = 0; str[i]; i++) {
        str[i] = LOWER(str[i]);
    }
}

/*
 * Compare strings, case insensitive.
 * Return true if the strings match; null arguments do not match.
 */
bool str_cmp(const char *astr, const char *bstr) {
    if (astr == NULL) {
        bug("Str_cmp: null astr.", 0);
        return false;
    }

    if (bstr == NULL) {
        bug("Str_cmp: null bstr.", 0);
        return false;
    }

    return strcasecmp(astr, bstr) == 0;
}

/* Return true if astr is a case-insensitive prefix of bstr. */
bool str_prefix(const char *astr, const char *bstr) {
    if (astr == NULL) {
        bug("Strn_cmp: null astr.", 0);
        return false;
    }

    if (bstr == NULL) {
        bug("Strn_cmp: null bstr.", 0);
        return false;
    }

    for (; *astr; astr++, bstr++) {
        if (LOWER(*astr) != LOWER(*bstr)) {
            return false;
        }
    }

    return true;
}

/* Return true if astr occurs in bstr, ignoring case. */
bool str_infix(const char *astr, const char *bstr) {
    size_t sstr1;
    size_t sstr2;
    char c0;

    if ((c0 = LOWER(astr[0])) == '\0') {
        return true;
    }

    sstr1 = strlen(astr);
    sstr2 = strlen(bstr);

    if (sstr1 > sstr2) {
        return false;
    }
    for (size_t i = 0; i <= sstr2 - sstr1; i++) {
        if (c0 == LOWER(bstr[i]) && str_prefix(astr, bstr + i)) {
            return true;
        }
    }

    return false;
}

/* Return true if astr is a case-insensitive suffix of bstr. */
bool str_suffix(const char *astr, const char *bstr) {
    size_t sstr1 = strlen(astr);
    size_t sstr2 = strlen(bstr);

    return sstr1 <= sstr2 && str_cmp(astr, bstr + sstr2 - sstr1);
}

/*
 * Returns an initial-capped string.
 */
char *capitalize(const char *str) {
    static char strcap[MAX_STRING_LENGTH];
    size_t i;

    for (i = 0; i < sizeof(strcap) - 1 && str[i] != '\0'; i++) {
        strcap[i] = LOWER(str[i]);
    }
    strcap[i] = '\0';
    strcap[0] = UPPER(strcap[0]);
    return strcap;
}