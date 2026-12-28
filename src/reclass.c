#include <string.h>

#include "birthsign.h"
#include "reclass.h"
#include "const.h"
#include "skills.h"

/* Prepare the legacy level-one reset in the same snapshot as the bank deposit. */
bool reclass_prepare(BANK_SNAPSHOT *snapshot, CHAR_DATA *ch, int new_class) {
    if (!ch || new_class < 0 || new_class >= MAX_CLASS || ch->race < 0 || ch->race >= MAX_PC_RACE ||
        !bank_prepare_reclass(snapshot, ch)) {
        return false;
    }
    CHAR_DATA *candidate = &snapshot->character;
    PC_DATA *pc = candidate->pcdata;
    pc->old_class = candidate->class;
    candidate->class = new_class;
    REMOVE_BIT(candidate->act, PLR_WERE | PLR_VAMP | PLR_MUMMY | PLR_KILLER | PLR_THIEF);
    REMOVE_BIT(candidate->mhs, MHS_OLD_RECLASS);
    SET_BIT(candidate->act, PLR_RECLASS);
    for (int i = 0; i < MAX_STATS; i++) {
        candidate->perm_stat[i] = pc_race_table[candidate->race].stats[i];
        candidate->mod_stat[i] = 0;
    }
    candidate->affected = NULL;
    candidate->flash_affected = NULL;
    candidate->damaged = NULL;
    candidate->affected_by = race_table[candidate->race].aff;
    candidate->affected_by_ext = 0;
    candidate->imm_flags |= race_table[candidate->race].imm;
    candidate->res_flags |= race_table[candidate->race].res;
    candidate->vuln_flags |= race_table[candidate->race].vuln;
    candidate->form = race_table[candidate->race].form;
    candidate->parts = race_table[candidate->race].parts;
    candidate->size = pc_race_table[candidate->race].size;
    candidate->sex = pc->true_sex;
    pc->retrain = pc->half_train = pc->half_retrain = 0;
    pc->trained_hit = pc->trained_mana = pc->trained_move = 0;
    pc->pref_stat = pc->deity_favor_timer = pc->specialize = 0;
    candidate->kit = candidate->species_enemy = 0;
    pc->points = pc_race_table[candidate->race].points;
    memset(pc->learned, 0, sizeof(pc->learned));
    memset(pc->old_learned, 0, sizeof(pc->old_learned));
    memset(pc->group_known, 0, sizeof(pc->group_known));
    for (int i = 0; i < 5 && pc_race_table[candidate->race].skills[i]; i++) {
        group_add(candidate, pc_race_table[candidate->race].skills[i], false);
    }
    pc->perm_hit = candidate->max_hit = candidate->hit = 20;
    pc->perm_mana = candidate->max_mana = candidate->mana = 100;
    pc->perm_move = candidate->max_move = candidate->move = 100;
    candidate->wimpy = 5;
    candidate->practice = 5;
    candidate->train = 3;
    candidate->level = 1;
    birthsign_rebase_resources(candidate);
    birthsign_refresh_resources(candidate);
    candidate->exp = 0;
    candidate->clan = 0;
    pc->rank = pc->sac = 0;
    candidate->trumps = 0;
    candidate->hitroll = candidate->damroll = candidate->saving_throw = 0;
    pc->second_hitroll = pc->second_damroll = 0;
    for (int i = 0; i < 4; i++) {
        candidate->armor[i] = 100;
    }
    candidate->carry_number = candidate->carry_weight = 0;
    candidate->position = POS_RESTING;
    return true;
}
