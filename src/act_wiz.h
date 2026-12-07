#pragma once

#include "types.h"

void remove_highlander(CHAR_DATA *ch, CHAR_DATA *victim);
void do_outfit(CHAR_DATA *ch, char *argument);
void do_echo(CHAR_DATA *ch, char *argument);
void do_return(CHAR_DATA *ch, char *argument);
void return_switched_character(DESCRIPTOR_DATA *d);
void wiznet(char *string, CHAR_DATA *ch, OBJ_DATA *obj, long flag, long flag_skip, int min_level);
void pnet(char *string, CHAR_DATA *ch, OBJ_DATA *obj, long flag, long flag_skip, int min_level);
