#pragma once

/*
 * Extra description data for a room or object.
 */
struct extra_descr_data {
    EXTRA_DESCR_DATA *next; /* Next in list                     */
    bool valid;
    char *keyword;     /* Keyword in look/examine          */
    char *description; /* What to see                      */
};

#include "types.h"
