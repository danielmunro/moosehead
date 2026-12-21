#pragma once

#include "character.h"
#include "object.h"

#define VAULT_CAPACITY 50

typedef struct bank_shadow_object BANK_SHADOW_OBJECT;

typedef struct bank_snapshot {
    CHAR_DATA character;
    PC_DATA pcdata;
    BANK_SHADOW_OBJECT *objects;
} BANK_SNAPSHOT;

bool bank_coins(CHAR_DATA *ch, const char *argument, bool deposit);
bool bank_has_changer(CHAR_DATA *ch);
bool bank_inventory_saveable(CHAR_DATA *ch);
void bank_snapshot_init(BANK_SNAPSHOT *snapshot, CHAR_DATA *ch);
void bank_snapshot_free(BANK_SNAPSHOT *snapshot);
bool bank_prepare_reclass(BANK_SNAPSHOT *snapshot, CHAR_DATA *ch);
bool bank_prepare_recreate(BANK_SNAPSHOT *snapshot, CHAR_DATA *ch);
OBJ_DATA *bank_shadow_find(BANK_SNAPSHOT *snapshot, OBJ_DATA *original);
void bank_unlink_object(OBJ_DATA **list, OBJ_DATA *obj);
int vault_item_count(OBJ_DATA *items);
bool vault_item_saveable_in_inventory(CHAR_DATA *ch, OBJ_DATA *obj, int depth);
bool vault_item_allowed(CHAR_DATA *ch, OBJ_DATA *obj, int depth);
bool bank_commodity_syntax(char *item, char *amount);
bool bank_commodity_is_standard(const OBJ_DATA *obj);
