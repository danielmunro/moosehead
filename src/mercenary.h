#pragma once

#include "types.h"

#define MERCENARY_OFFICE_VNUM 9630
#define MERCENARY_CLERK_VNUM 9799
#define MERCENARY_GUARDIAN_VNUM 9796
#define MERCENARY_HEALER_VNUM 9797
#define MERCENARY_STRIKER_VNUM 9798
#define MERCENARY_PRICE 1000
#define MERCENARY_DURATION 72

void do_mercenary(CHAR_DATA *ch, char *argument);
bool mercenary_has_contracts(const CHAR_DATA *owner);
bool mercenary_hire(CHAR_DATA *owner, int role);
bool mercenary_renew(CHAR_DATA *owner, int slot);
bool mercenary_dismiss(CHAR_DATA *owner, int slot);
struct mercenary_contract;
bool mercenary_snapshot(const struct mercenary_contract *contract, struct mercenary_contract *snapshot);

/* Restore only after the owner enters the world, never during file parsing. */
void mercenary_combat_action(CHAR_DATA *mobile);
void mercenary_death_line(CHAR_DATA *mobile);
bool mercenary_blocks_pvp(const CHAR_DATA *attacker, const CHAR_DATA *victim);
bool mercenary_tick(CHAR_DATA *mobile);
bool mercenary_depart_if_expired(CHAR_DATA *mobile);
void mercenary_group_changed(CHAR_DATA *owner);
void mercenary_owner_fled(CHAR_DATA *owner, ROOM_INDEX_DATA *room);
void mercenary_restore(CHAR_DATA *owner);
void mercenary_update_levels(CHAR_DATA *owner);
void mercenary_owner_extracted(CHAR_DATA *owner);
void mercenary_mobile_extracted(CHAR_DATA *mobile);
