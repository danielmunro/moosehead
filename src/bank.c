#include <errno.h>
#include <gc.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bank.h"
#include "affect.h"
#include "area.h"
#include "comm.h"
#include "handler.h"
#include "input.h"
#include "room.h"
#include "save.h"
#include "skills.h"
#include "string_util.h"
#include "tables.h"

/* Handle coin transactions without changing the live balance before saving. */
bool bank_coins(CHAR_DATA *ch, const char *argument, bool deposit) {
    char first[MAX_INPUT_LENGTH], second[MAX_INPUT_LENGTH], input[MAX_INPUT_LENGTH];
    char *amount_text, *currency, *separator, *end;
    snprintf(input, sizeof(input), "%s", argument);
    char *remaining = one_argument(input, first);
    remaining = one_argument(remaining, second);
    separator = strchr(first, '*');
    if (separator) {
        *separator = '\0';
        amount_text = first;
        currency = separator + 1;
    } else {
        amount_text = first;
        currency = second;
    }
    bool gold = str_cmp(currency, "gold");
    if (!gold && !str_cmp(currency, "silver")) {
        return false;
    }
    if (!bank_has_changer(ch)) {
        return true;
    }
    if ((separator && second[0]) || remaining[0] || !is_number(amount_text)) {
        send_to_char("Specify a positive amount of gold or silver.\n\r", ch);
        return true;
    }
    errno = 0;
    long amount = strtol(amount_text, &end, 10);
    if (errno == ERANGE || *end || amount <= 0 || amount > INT_MAX) {
        send_to_char("Specify a valid amount of gold or silver.\n\r", ch);
        return true;
    }
    long carried = gold ? ch->gold : ch->silver;
    int balance = gold ? ch->vault_gold : ch->vault_silver;
    if (balance < 0 || carried < 0 || (deposit && (carried < amount || amount > INT_MAX - balance)) ||
        (!deposit && (balance < amount || amount > LONG_MAX - carried))) {
        send_to_char("You cannot transfer that amount.\n\r", ch);
        return true;
    }
    if (!deposit) {
        long after_gold = gold ? ch->gold + amount : ch->gold;
        long after_silver = gold ? ch->silver : ch->silver + amount;
        long gold_weight = after_gold / 5 * 2 + after_gold % 5 * 2 / 5;
        long weight = ch->carry_weight + gold_weight + after_silver / 10;
        if (weight > can_carry_w(ch)) {
            send_to_char("You cannot carry that much weight.\n\r", ch);
            return true;
        }
    }
    CHAR_DATA candidate = *ch;
    PC_DATA candidate_pc = *ch->pcdata;
    candidate.pcdata = &candidate_pc;
    if (gold) {
        candidate.gold += deposit ? -amount : amount;
        candidate.vault_gold += deposit ? amount : -amount;
    } else {
        candidate.silver += deposit ? -amount : amount;
        candidate.vault_silver += deposit ? amount : -amount;
    }
    if (candidate.desc && candidate.desc->original) {
        send_to_char("You cannot use the bank while switched.\n\r", ch);
        return true;
    }
    if (!bank_inventory_saveable(&candidate)) {
        send_to_char("You are carrying something that cannot be saved; the transaction was cancelled.\n\r", ch);
        return true;
    }
    if (!save_char_obj(&candidate)) {
        send_to_char("Unable to save your transaction. Please try again.\n\r", ch);
        return true;
    }
    ch->gold = candidate.gold;
    ch->silver = candidate.silver;
    ch->vault_gold = candidate.vault_gold;
    ch->vault_silver = candidate.vault_silver;
    char message[MAX_STRING_LENGTH];
    snprintf(message,
             sizeof(message),
             "You %s %ld %s. Bank balance: %d gold, %d silver, %d eggs, %d platinum bricks.\n\r",
             deposit ? "deposit" : "withdraw",
             amount,
             gold ? "gold" : "silver",
             ch->vault_gold,
             ch->vault_silver,
             ch->pcdata->bank_eggs,
             ch->pcdata->bank_bricks);
    send_to_char(message, ch);
    return true;
}

struct bank_shadow_object {
    OBJ_DATA object;
    OBJ_DATA *original;
    struct bank_shadow_object *next;
};

static OBJ_DATA *bank_shadow_list(BANK_SNAPSHOT *snapshot, OBJ_DATA *objects) {
    OBJ_DATA *head = NULL;
    OBJ_DATA **tail = &head;
    for (OBJ_DATA *obj = objects; obj; obj = obj->next_content) {
        BANK_SHADOW_OBJECT *shadow = GC_MALLOC(sizeof(*shadow));
        shadow->object = *obj;
        shadow->object.next_content = NULL;
        shadow->original = obj;
        shadow->next = snapshot->objects;
        snapshot->objects = shadow;
        *tail = &shadow->object;
        tail = &shadow->object.next_content;
    }
    return head;
}

void bank_snapshot_init(BANK_SNAPSHOT *snapshot, CHAR_DATA *ch) {
    memset(snapshot, 0, sizeof(*snapshot));
    snapshot->character = *ch;
    snapshot->pcdata = *ch->pcdata;
    snapshot->character.pcdata = &snapshot->pcdata;
    snapshot->character.carrying = bank_shadow_list(snapshot, ch->carrying);
    snapshot->character.vault = bank_shadow_list(snapshot, ch->vault);
}

void bank_snapshot_free(BANK_SNAPSHOT *snapshot) {
    BANK_SHADOW_OBJECT *shadow = snapshot->objects;
    while (shadow) {
        BANK_SHADOW_OBJECT *next = shadow->next;
        GC_FREE(shadow);
        shadow = next;
    }
}

OBJ_DATA *bank_shadow_find(BANK_SNAPSHOT *snapshot, OBJ_DATA *original) {
    for (BANK_SHADOW_OBJECT *shadow = snapshot->objects; shadow; shadow = shadow->next) {
        if (shadow->original == original) {
            return &shadow->object;
        }
    }
    return NULL;
}

void bank_unlink_object(OBJ_DATA **list, OBJ_DATA *obj) {
    while (*list && *list != obj) {
        list = &(*list)->next_content;
    }
    if (*list) {
        *list = obj->next_content;
        obj->next_content = NULL;
    }
}

int vault_item_count(OBJ_DATA *items) {
    int count = 0;
    for (OBJ_DATA *obj = items; obj; obj = obj->next_content) {
        count++;
        if (obj->contains) {
            count += vault_item_count(obj->contains);
        }
        if (count > VAULT_CAPACITY) {
            return count;
        }
    }
    return count;
}

bool vault_item_saveable_in_inventory(CHAR_DATA *ch, OBJ_DATA *obj, int depth) {
    if (depth >= 100 || !obj->pIndexData ||
        (obj->pIndexData->area && obj->pIndexData->area->under_develop && !IS_IMMORTAL(ch))) {
        return false;
    }
    if (ch->pcdata->logout_tracker == 0 && ((ch->level < obj->level - 2 && obj->item_type != ITEM_CONTAINER) ||
                                            (obj->item_type == ITEM_KEY && obj->wear_loc == WEAR_NONE) ||
                                            (obj->item_type == ITEM_MAP && !obj->value[0]))) {
        return false;
    }
    for (OBJ_DATA *inside = obj->contains; inside; inside = inside->next_content) {
        if (!vault_item_saveable_in_inventory(ch, inside, depth + 1)) {
            return false;
        }
    }
    return true;
}

bool bank_inventory_saveable(CHAR_DATA *ch) {
    for (OBJ_DATA *obj = ch->carrying; obj; obj = obj->next_content) {
        if (!vault_item_saveable_in_inventory(ch, obj, 0)) {
            return false;
        }
    }
    return true;
}

bool vault_item_allowed(CHAR_DATA *ch, OBJ_DATA *obj, int depth) {
    if (depth >= 100 || !obj->pIndexData || obj->item_type == ITEM_CORPSE_PC || obj->item_type == ITEM_CORPSE_NPC ||
        obj->owner || obj->loot_track || (obj->link_name && !str_cmp(obj->link_name, ch->name)) ||
        IS_OBJ_STAT(obj, ITEM_INVENTORY) ||
        (obj->pIndexData->area && obj->pIndexData->area->under_develop && !IS_IMMORTAL(ch))) {
        return false;
    }
    if (ch->pcdata->logout_tracker == 0 && ((ch->level < obj->level - 2 && obj->item_type != ITEM_CONTAINER) ||
                                            (obj->item_type == ITEM_KEY && obj->wear_loc == WEAR_NONE) ||
                                            (obj->item_type == ITEM_MAP && !obj->value[0]))) {
        return false;
    }
    if (obj->material == NULL && obj->pIndexData->material != NULL) {
        return false;
    }
    for (AFFECT_DATA *affect = obj->affected; affect; affect = affect->next) {
        if (affect->type < 0 || affect->type >= MAX_SKILL || skill_table[affect->type].name == NULL) {
            return false;
        }
    }
    for (OBJ_DATA *inside = obj->contains; inside; inside = inside->next_content) {
        if (!vault_item_allowed(ch, inside, depth + 1)) {
            return false;
        }
    }
    return true;
}

/* Prepare a complete deposit without changing the live character or its objects. */
static bool bank_prepare_transfer(BANK_SNAPSHOT *snapshot, CHAR_DATA *ch, bool allow_no_remove) {
    if (!ch || IS_NPC(ch) || !ch->pcdata || ch->gold < 0 || ch->silver < 0 || ch->vault_gold < 0 ||
        ch->vault_silver < 0 || ch->gold > INT_MAX - ch->vault_gold || ch->silver > INT_MAX - ch->vault_silver) {
        return false;
    }
    int count = vault_item_count(ch->vault);
    if (count > VAULT_CAPACITY) {
        return false;
    }
    for (OBJ_DATA *obj = ch->carrying; obj; obj = obj->next_content) {
        if (!vault_item_allowed(ch, obj, 0) ||
            (!allow_no_remove && obj->wear_loc != WEAR_NONE && IS_OBJ_STAT(obj, ITEM_NOREMOVE))) {
            return false;
        }
        count += 1 + vault_item_count(obj->contains);
        if (count > VAULT_CAPACITY) {
            return false;
        }
    }
    bank_snapshot_init(snapshot, ch);
    OBJ_DATA *item = snapshot->character.carrying;
    snapshot->character.carrying = NULL;
    while (item) {
        OBJ_DATA *next = item->next_content;
        item->carried_by = NULL;
        item->vault_owner = ch;
        item->wear_loc = WEAR_NONE;
        if (IS_SET(item->extra_flags, ITEM_NODROP | ITEM_NOREMOVE)) {
            REMOVE_BIT(item->extra_flags2, ITEM2_TEMP_UNCURSED);
        }
        if (!IS_IMMORTAL(ch)) {
            item->prev_owner = ch->name;
        }
        item->next_content = snapshot->character.vault;
        snapshot->character.vault = item;
        item = next;
    }
    snapshot->character.vault_gold += ch->gold;
    snapshot->character.vault_silver += ch->silver;
    snapshot->character.gold = 0;
    snapshot->character.silver = 0;
    return true;
}

bool bank_prepare_reclass(BANK_SNAPSHOT *snapshot, CHAR_DATA *ch) { return bank_prepare_transfer(snapshot, ch, false); }

bool bank_prepare_recreate(BANK_SNAPSHOT *snapshot, CHAR_DATA *ch) { return bank_prepare_transfer(snapshot, ch, true); }

bool bank_has_changer(CHAR_DATA *ch) {
    if (IS_NPC(ch) || !ch->pcdata || !ch->in_room || (ch->desc && ch->desc->original)) {
        send_to_char("You cannot use the bank.\n\r", ch);
        return false;
    }
    for (CHAR_DATA *banker = ch->in_room->people; banker; banker = banker->next_in_room) {
        if (IS_NPC(banker) && IS_SET(banker->act, ACT_IS_CHANGER)) {
            return true;
        }
    }
    send_to_char("You don't see any trustworthy bankers around.\n\r", ch);
    return false;
}

bool bank_commodity_syntax(char *item, char *amount) {
    char *separator = strchr(item, '*');
    if (separator) {
        if (amount[0]) {
            return false;
        }
        *separator = '\0';
        snprintf(amount, MAX_INPUT_LENGTH, "%s", item);
        memmove(item, separator + 1, strlen(separator + 1) + 1);
    } else if (str_prefix("all.", item)) {
        if (amount[0]) {
            return false;
        }
        memmove(item, item + 4, strlen(item + 4) + 1);
        snprintf(amount, MAX_INPUT_LENGTH, "all");
    }
    return true;
}

bool bank_commodity_is_standard(const OBJ_DATA *obj) {
    const OBJ_INDEX_DATA *index = obj->pIndexData;
    if (obj->contains || obj->link_name || obj->owner || obj->loot_track || obj->loot_next || obj->enchanted ||
        obj->affected || obj->extra_descr || obj->timer || obj->stolen_timer || obj->wear_timer || obj->damaged ||
        obj->warps || obj->condition || obj->extra_flags2 || obj->item_type != index->item_type ||
        obj->extra_flags != index->extra_flags || obj->wear_flags != index->wear_flags ||
        obj->weight != index->weight || obj->cost != index->cost || obj->level != index->level ||
        IS_OBJ_STAT(obj, ITEM_NODROP | ITEM_MELT_DROP | ITEM_INVENTORY)) {
        return false;
    }
    if (!obj->name || !index->name || !obj->short_descr || !index->short_descr || !obj->description ||
        !index->description || !obj->material || !index->material || strcmp(obj->name, index->name) ||
        strcmp(obj->short_descr, index->short_descr) || strcmp(obj->description, index->description) ||
        strcmp(obj->material, index->material)) {
        return false;
    }
    for (int i = 0; i < 5; i++) {
        if (obj->value[i] != index->value[i]) {
            return false;
        }
    }
    return true;
}
