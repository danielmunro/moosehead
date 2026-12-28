#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "birthsign.h"
#include "recreate.h"
#include "act_wiz.h"
#include "character.h"
#include "clan.h"
#include "const.h"
#include "area.h"
#include "db.h"
#include "handler.h"
#include "room.h"
#include "comm.h"
#include "game.h"
#include "deity.h"
#include "skills.h"
#include "recycle.h"
#include "recreate_journal.h"
#include "save.h"
#include "live_edit.h"
#include "string_util.h"

bool recreate_experience(int experience, int old_rate, bool remorted, int *result) {
    if (!result || experience < 0 || old_rate <= 0) {
        return false;
    }

    long long total = experience;
    if (remorted) {
        total += (long long)(LEVEL_HERO - 25) * old_rate;
    }
    if (total > INT_MAX) {
        return false;
    }
    *result = (int)total;
    return true;
}

int recreate_qualifying_level(int experience, int new_rate) {
    if (experience < 0 || new_rate <= 0) {
        return 1;
    }
    int level = experience / new_rate;
    if (level < 1) {
        return 1;
    }
    return level > LEVEL_HERO ? LEVEL_HERO : level;
}

RECREATE_ELIGIBILITY recreate_eligibility(const CHAR_DATA *ch) {
    if (!ch || IS_NPC(ch) || !ch->pcdata || !ch->desc || ch->desc->original) {
        return RECREATE_BAD_SESSION;
    }
    DESCRIPTOR_DATA *descriptor = ch->desc;
    bool playing = descriptor->character == ch && descriptor->connected == CON_PLAYING;
    bool reviewing = descriptor->recreate_creation && descriptor->recreate_original == ch && descriptor->character &&
                     descriptor->character != ch && descriptor->connected == CON_RECREATE_CONFIRM;
    if (!playing && !reviewing) {
        return RECREATE_BAD_SESSION;
    }
    if (IS_SET(ch->act, PLR_DENY | PLR_FREEZE)) {
        return RECREATE_RESTRICTED;
    }
    if (ch->fighting || IS_SET(ch->mhs, MHS_HIGHLANDER | MHS_GLADIATOR)) {
        return RECREATE_IN_COMBAT_OR_EVENT;
    }
    if (IS_SET(ch->mhs, MHS_SHAPESHIFTED | MHS_SHAPEMORPHED)) {
        return RECREATE_TRANSFORMED;
    }
    if (IS_SET(ch->act, PLR_RECLASS)) {
        return RECREATE_PENDING_RECLASS;
    }
    if (ch->pcdata->debit_level > 0 && ch->level < LEVEL_HERO) {
        return RECREATE_DEBIT_LEVELS;
    }

    CLAN_CHAR *member = ch->pcdata->clan_info;
    if (member && !member->clan) {
        return RECREATE_INVALID_CLAN;
    }
    if (member && !member->clan->default_clan) {
        if (member->rank == MAX_RANK) {
            return RECREATE_CLAN_LEADER;
        }
        bool found_member = false;
        bool another_member = false;
        for (CLAN_CHAR *other = member->clan->members; other; other = other->next) {
            if (other == member) {
                found_member = true;
            } else {
                another_member = true;
            }
        }
        if (!found_member) {
            return RECREATE_INVALID_CLAN;
        }
        if (!another_member) {
            return RECREATE_LAST_CLAN_MEMBER;
        }
    }
    return RECREATE_READY;
}

CHAR_DATA *recreate_new_draft(const CHAR_DATA *original) {
    if (!original || !original->name || !original->pcdata || IS_NPC(original)) {
        return NULL;
    }
    CHAR_DATA *draft = new_char();
    draft->pcdata = new_pcdata();
    draft->gen_data = new_gen_data();
    draft->gen_data->bonus_points = 50;
    draft->name = str_dup(original->name);
    draft->id = original->id;
    draft->pcdata->birthsign = original->pcdata->birthsign;
    draft->race = race_lookup("human");
    return draft;
}

static bool recreation_contains(CHAR_DATA *head, CHAR_DATA *target, bool room_list) {
    for (CHAR_DATA *ch = head; ch; ch = room_list ? ch->next_in_room : ch->next) {
        if (ch == target) {
            return true;
        }
    }
    return false;
}

static bool recreation_references(const CHAR_DATA *ch, const CHAR_DATA *target) {
    return ch->master == target || ch->leader == target || ch->pet == target || ch->fighting == target ||
           ch->riding == target || ch->passenger == target || ch->grab_by == target || ch->grabbing == target ||
           ch->qchar == target || ch->follower == target || ch->next_groupmate == target ||
           (ch->pcdata && (ch->pcdata->pulse_target == target || ch->pcdata->req_trade == target ||
                           ch->pcdata->glad_bet_on == target));
}

static void recreation_unlink(CHAR_DATA *ch) {
    CHAR_DATA **link = &char_list;
    while (*link != ch) {
        link = &(*link)->next;
    }
    *link = ch->next;
    ch->next = NULL;
    link = &ch->in_room->people;
    while (*link != ch) {
        link = &(*link)->next_in_room;
    }
    *link = ch->next_in_room;
    ch->next_in_room = NULL;
    if (!IS_NPC(ch)) {
        ch->in_room->area->nplayer--;
    }
    OBJ_DATA *light = get_eq_char(ch, WEAR_LIGHT);
    if (light && light->item_type == ITEM_LIGHT && light->value[2] != 0 && ch->in_room->light > 0) {
        ch->in_room->light--;
    }
    ch->recreation_suspended = true;
}

static void recreation_relink(CHAR_DATA *ch) {
    if (!ch || !ch->recreation_suspended) {
        return;
    }
    ch->next = char_list;
    char_list = ch;
    ch->next_in_room = ch->in_room->people;
    ch->in_room->people = ch;
    if (!IS_NPC(ch)) {
        ch->in_room->area->nplayer++;
    }
    OBJ_DATA *light = get_eq_char(ch, WEAR_LIGHT);
    if (light && light->item_type == ITEM_LIGHT && light->value[2] != 0) {
        ch->in_room->light++;
    }
    ch->recreation_suspended = false;
}

bool recreate_suspend(CHAR_DATA *original) {
    if (!original || original->recreation_suspended || !original->in_room || !original->in_room->area ||
        !recreation_contains(char_list, original, false) ||
        !recreation_contains(original->in_room->people, original, true) || original->fighting || original->master ||
        (original->leader && original->leader != original) || original->riding || original->passenger ||
        original->grab_by || original->grabbing || original->trade || original->pnote || original->on) {
        return false;
    }
    CHAR_DATA *pet = original->pet;
    if (pet && (pet == original || pet->recreation_suspended || !pet->in_room || !pet->in_room->area || pet->fighting ||
                !recreation_contains(char_list, pet, false) || !recreation_contains(pet->in_room->people, pet, true))) {
        return false;
    }
    for (CHAR_DATA *other = char_list; other; other = other->next) {
        if (other != original && other != pet &&
            (recreation_references(other, original) || (pet && recreation_references(other, pet)))) {
            return false;
        }
    }
    recreation_unlink(original);
    if (pet) {
        recreation_unlink(pet);
    }
    return true;
}

void recreate_resume(CHAR_DATA *original) {
    if (!original) {
        return;
    }
    recreation_relink(original);
    recreation_relink(original->pet);
}

bool recreate_cancel(DESCRIPTOR_DATA *descriptor) {
    if (!descriptor || !descriptor->recreate_original) {
        return false;
    }
    CHAR_DATA *draft = descriptor->character;
    CHAR_DATA *original = descriptor->recreate_original;
    if (original->pcdata && original->pcdata->clan_info) {
        original->pcdata->clan_info = find_char_clan(original->name);
    }
    recreate_resume(original);
    descriptor->inbuf[0] = '\0';
    descriptor->recreate_original = NULL;
    descriptor->recreate_creation = false;
    descriptor->character = original;
    descriptor->connected = CON_PLAYING;
    original->desc = descriptor;
    if (draft && draft != original) {
        draft->desc = NULL;
        free_char(draft);
    }
    return true;
}

bool recreate_prepare(BANK_SNAPSHOT *snapshot, CHAR_DATA *original, const CHAR_DATA *draft) {
    if (!snapshot || !original || !original->pcdata || !draft || !draft->pcdata || original->class < 0 ||
        original->class >= MAX_CLASS || draft->class < 0 || draft->class >= MAX_CLASS || draft->pcdata->old_class < 0 ||
        draft->pcdata->old_class >= MAX_CLASS || draft->race <= 0 || draft->race >= MAX_PC_RACE) {
        return false;
    }
    if (draft->pcdata->birthsign < BIRTHSIGN_NONE || draft->pcdata->birthsign > BIRTHSIGN_COUNT ||
        (original->pcdata->birthsign && draft->pcdata->birthsign != original->pcdata->birthsign)) {
        return false;
    }
    int original_race = IS_SET(original->mhs, MHS_SHAPESHIFTED) ? original->save_race : original->race;
    if (original_race < 0 || original_race >= MAX_PC_RACE) {
        return false;
    }
    bool remorted = IS_SET(original->act, PLR_VAMP | PLR_WERE | PLR_MUMMY);
    int experience;
    if (!recreate_experience(original->exp, exp_per_level(original, original->pcdata->points), remorted, &experience) ||
        !bank_prepare_recreate(snapshot, original)) {
        return false;
    }

    CHAR_DATA *candidate = &snapshot->character;
    PC_DATA *pc = candidate->pcdata;
    const PC_DATA *build = draft->pcdata;
    candidate->race = draft->race;
    candidate->class = draft->class;
    candidate->sex = draft->sex;
    candidate->alignment = draft->alignment;
    candidate->level = 1;
    /* A recreated character starts at the public recall room on its next load. */
    candidate->in_room = NULL;
    candidate->was_in_room = NULL;
    candidate->exp = experience;
    candidate->trust = candidate->icg = 0;
    candidate->icg_bits = candidate->wiznet = 0;
    candidate->invis_level = candidate->incog_level = 0;
    REMOVE_BIT(candidate->act, PLR_VAMP | PLR_WERE | PLR_MUMMY | PLR_RECLASS | PLR_THIEF | PLR_KILLER | PLR_THUG |
                                   PLR_HOLYLIGHT | PLR_CANCLAN);
    candidate->mhs &= MHS_LISTEN | MHS_NOMOUNT | MHS_NORESCUE | MHS_FULL_SAC | MHS_BANISH | MHS_CURSE;
    SET_BIT(candidate->mhs, MHS_KAETH_CLEAN);
    candidate->kit = candidate->species_enemy = candidate->home_terrain = 0;
    candidate->clan = candidate->trumps = 0;
    candidate->join = NULL;
    candidate->pet = NULL;
    candidate->affected = candidate->flash_affected = NULL;
    candidate->damaged = NULL;
    candidate->affected_by = draft->affected_by;
    candidate->affected_by_ext = draft->affected_by_ext;
    candidate->imm_flags = draft->imm_flags;
    candidate->res_flags = draft->res_flags;
    candidate->vuln_flags = draft->vuln_flags;
    candidate->form = draft->form;
    candidate->parts = draft->parts;
    candidate->size = draft->size;
    memcpy(candidate->perm_stat, draft->perm_stat, sizeof(candidate->perm_stat));
    memset(candidate->mod_stat, 0, sizeof(candidate->mod_stat));
    candidate->hit = candidate->max_hit = pc->perm_hit = 20;
    candidate->mana = candidate->max_mana = pc->perm_mana = 100;
    candidate->move = candidate->max_move = pc->perm_move = 100;
    candidate->practice = 5;
    candidate->train = 4;
    candidate->skill_points = 0;
    candidate->carry_number = candidate->carry_weight = 0;
    candidate->hitroll = candidate->damroll = candidate->saving_throw = 0;
    for (int i = 0; i < 4; i++) {
        candidate->armor[i] = 100;
    }
    candidate->position = POS_STANDING;
    candidate->timer = candidate->wait = candidate->daze = candidate->life_timer = 0;
    candidate->wimpy = 5;
    pc->birthsign = build->birthsign;
    birthsign_rebase_resources(candidate);
    birthsign_refresh_resources(candidate);
    pc->surname = build->surname;
    pc->old_class = build->old_class;
    pc->true_sex = build->true_sex;
    pc->points = build->points;
    pc->pref_stat = build->pref_stat;
    pc->deity = build->deity;
    for (int i = 0; i < MAX_SKILL; i++) {
        pc->learned[i] = build->learned[i] > 0 ? 1 : 0;
    }
    for (int i = 0; weapon_table[i].name; i++) {
        int skill = *weapon_table[i].gsn;
        if (build->learned[skill] == 80) {
            pc->learned[skill] = 80;
        }
    }
    memcpy(pc->group_known, build->group_known, sizeof(pc->group_known));
    memset(pc->old_learned, 0, sizeof(pc->old_learned));
    memset(pc->last_learned, 0, sizeof(pc->last_learned));
    pc->recreate_required = false;
    pc->debit_level = pc->rank = pc->save_clan = 0;
    pc->clan_info = NULL;
    pc->clan_flags = 0;
    pc->sac = pc->deity_favor = pc->deity_favor_timer = 0;
    pc->deity_trial = pc->deity_trial_timer = pc->deity_timer = pc->new_deity = pc->switched = 0;
    pc->node = pc->capped = pc->specialize = pc->savant = 0;
    pc->condition[COND_DRUNK] = 0;
    pc->condition[COND_THIRST] = pc->condition[COND_FULL] = pc->condition[COND_HUNGER] = 48;
    pc->bounty = 0;
    pc->retrain = pc->half_train = pc->half_retrain = 0;
    pc->trained_hit = pc->trained_mana = pc->trained_move = 0;
    pc->second_hitroll = pc->second_damroll = 0;
    pc->outcT = pc->ruffT = pc->matookT = 0;
    pc->quit_time = pc->barbarian = pc->mutant_timer = 0;
    pc->skill_point_timer = pc->skill_point_tracker = pc->logout_tracker = 0;
    pc->gladiator_attack_timer = pc->gladiator_team = pc->last_attacked_by_timer = 0;
    pc->abolish_timer = pc->wraith_timer = pc->ambush_timer = pc->trap_timer = pc->convert_timer = 0;
    pc->old_c_clan = pc->old_c_hours = pc->old_c_rank = 0;
    pc->glad_bet_on = NULL;
    pc->glad_bet_amt = pc->glad_tot_bet = 0;
    memset(pc->highlander_data, 0, sizeof(pc->highlander_data));
    memset(&pc->edit, 0, sizeof(pc->edit));
    pc->edit_flags = 0;
    return true;
}

bool recreate_preview(char *output, size_t size, CHAR_DATA *original, const CHAR_DATA *draft) {
    if (!output || !size) {
        return false;
    }
    BANK_SNAPSHOT snapshot;
    if (!recreate_prepare(&snapshot, original, draft)) {
        return false;
    }
    CHAR_DATA *candidate = &snapshot.character;
    int new_rate = exp_per_level(candidate, candidate->pcdata->points);
    int old_race = IS_SET(original->mhs, MHS_SHAPESHIFTED) ? original->save_race : original->race;
    const char *clan_name = original->pcdata->clan_info && original->pcdata->clan_info->clan
                                ? original->pcdata->clan_info->clan->name
                                : "none";
    if (!clan_name) {
        clan_name = "unknown";
    }
    int deity = candidate->pcdata->deity;
    const char *deity_name = deity >= 0 && deity < MAX_DEITY ? deity_table[deity].pname : "unknown";
    int refund = candidate->exp - original->exp;
    bool remorted = IS_SET(original->act, PLR_VAMP | PLR_WERE | PLR_MUMMY);
    int forfeited_skill_points = remorted ? 0 : UMAX(0, original->pcdata->debit_level) * 10;
    int count = snprintf(
        output,
        size,
        "\n\rRecreation preview\n\r"
        "Build: level %d %s %s -> level 1 %s %s (origin %s)\n\r"
        "Surname: %s\n\r"
        "Strength %d, Intelligence %d, Wisdom %d, Dexterity %d, Constitution %d, Charisma %d\n\r"
        "Alignment %d; deity %s\n\r"
        "Experience: %d + %d remort refund = %d; new XP per level: %d\n\r"
        "You can claim levels up to %d individually.\n\r"
        "Debit levels forfeited: %d; associated skill-point awards: %d\n\r"
        "Clan membership (%s), merit, kit, remort, advancement resources, and old skill proficiency will be lost.\n\r"
        "Your carried and worn possessions and coins will go to your vault.\n\r"
        "Pets and their possessions will be lost. Deity favor, sacrifice points, trials, and bounty reset.\n\r"
        "Your name, account, history, playtime, and experience are retained.\n\r"
        "This change is irreversible. Type YES to confirm, or CANCEL to return to your character: ",
        original->level,
        race_table[old_race].name,
        class_table[original->class].name,
        race_table[candidate->race].name,
        class_table[candidate->class].name,
        class_table[candidate->pcdata->old_class].name,
        candidate->pcdata->surname ? candidate->pcdata->surname : "none",
        candidate->perm_stat[STAT_STR],
        candidate->perm_stat[STAT_INT],
        candidate->perm_stat[STAT_WIS],
        candidate->perm_stat[STAT_DEX],
        candidate->perm_stat[STAT_CON],
        candidate->perm_stat[STAT_SOC],
        candidate->alignment,
        deity_name,
        original->exp,
        refund,
        candidate->exp,
        new_rate,
        recreate_qualifying_level(candidate->exp, new_rate),
        original->pcdata->debit_level,
        forfeited_skill_points,
        clan_name);
    bank_snapshot_free(&snapshot);
    return count >= 0 && (size_t)count < size;
}

RECREATE_SAVE_RESULT recreate_commit_files(CHAR_DATA *original, const CHAR_DATA *draft, const char *directory,
                                           const char *player_path, const char *clan_path,
                                           const char *clan_messages_path) {
    if (!original || !original->pcdata || !draft || !directory || !player_path ||
        recreate_eligibility(original) != RECREATE_READY) {
        return RECREATE_SAVE_FAILED;
    }
    if (original->pet) {
        for (OBJ_DATA *item = original->pet->carrying; item; item = item->next_content) {
            if (!vault_item_allowed(original, item, 0)) {
                return RECREATE_SAVE_FAILED;
            }
        }
    }
    BANK_SNAPSHOT player;
    if (!recreate_prepare(&player, original, draft)) {
        return RECREATE_SAVE_FAILED;
    }
    /* Outfit the candidate before saving so its equipment is part of the transaction. */
    player.character.desc = NULL;
    do_outfit(&player.character, "");
    player.character.desc = original->desc;
    CLAN_CHAR *member = original->pcdata->clan_info;
    CLAN_DATA clan;
    bool have_clan = member != NULL;
    if (have_clan && (!clan_path || !clan_messages_path || member->personal || member->pers_plan ||
                      !clan_prepare_recreation(&clan, member->clan, member))) {
        while (player.character.carrying) {
            extract_obj(player.character.carrying);
        }
        bank_snapshot_free(&player);
        return RECREATE_SAVE_FAILED;
    }
    RECREATE_SAVE_RESULT result = RECREATE_SAVE_FAILED;
    char god_path[4096];
    bool remove_god_file = false;
    if (original->level >= LEVEL_IMMORTAL || original->trust >= LEVEL_IMMORTAL) {
        int n = snprintf(god_path,
                         sizeof(god_path),
                         "%s/gods/%s",
                         directory,
                         capitalize(original->name));
        if (n < 0 || (size_t)n >= sizeof(god_path)) {
            goto done;
        }
        struct stat info;
        if (stat(god_path, &info) == 0) {
            remove_god_file = true;
        } else if (errno != ENOENT) {
            goto done;
        }
    }
    const char *paths[4] = {player_path};
    size_t count = 1;
    if (have_clan) {
        paths[count++] = clan_path;
        paths[count++] = clan_messages_path;
    }
    if (remove_god_file) {
        paths[count++] = god_path;
    }
    if (!save_recreation_baseline(original)) {
        goto done;
    }
    RECREATE_JOURNAL_RESULT journal = recreate_journal_begin(directory, paths, count);
    if (journal != RECREATE_JOURNAL_STARTED) {
        if (journal == RECREATE_JOURNAL_RECOVERY_REQUIRED) {
            result = RECREATE_SAVE_RECOVERY_REQUIRED;
        }
        goto done;
    }
    if (!save_char_obj(&player.character) || (have_clan && !do_save_clan(&clan)) ||
        (remove_god_file && unlink(god_path) != 0)) {
        if (!recreate_journal_recover(directory)) {
            result = RECREATE_SAVE_RECOVERY_REQUIRED;
        }
        goto done;
    }
    if (!recreate_journal_finish(directory)) {
        result = RECREATE_SAVE_RECOVERY_REQUIRED;
        goto done;
    }
    result = RECREATE_SAVE_OK;

done:
    if (have_clan) {
        clan_free_recreation(&clan);
    }
    while (player.character.carrying) {
        extract_obj(player.character.carrying);
    }
    bank_snapshot_free(&player);
    return result;
}
