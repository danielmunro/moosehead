#include "../src/birthsign.h"
#include <limits.h>
#include <gc.h>
#include <sys/wait.h>
#include <unistd.h>

#include "../src/recreate.h"
#include "../src/character.h"
#include "../src/clan.h"
#include "../src/comm.h"
#include "../src/skills.h"
#include "../src/magic.h"
#include "../src/interp.h"
#include "../src/object.h"
#include "../src/area.h"
#include "../src/db.h"
#include "../src/room.h"

void obj_update(void);
void add_clan_skill(CHAR_DATA *ch, int sn);
void remove_clan_skill(CHAR_DATA *ch, int sn);
void do_level(CHAR_DATA *ch, char *argument);
#include "../src/recycle.h"

static bool recreate_candidate_case(int mode) {
    CHAR_DATA original = {0};
    CHAR_DATA draft = {0};
    PC_DATA original_pc = {0};
    PC_DATA draft_pc = {0};
    OBJ_INDEX_DATA item_index = {0};
    OBJ_DATA item = {0};
    original.pcdata = &original_pc;
    original.name = "Original";
    original.id = 1234;
    original.race = race_lookup("human");
    original.class = class_lookup("warrior");
    original.level = 51;
    original.exp = 51000;
    original.played = 5678;
    original.gold = 70;
    original.trust = 60;
    original.kit = 2;
    original.act = PLR_VAMP | PLR_KILLER | PLR_AUTOLOOT;
    original_pc.points = 40;
    original_pc.created_date = 123;
    original_pc.title = "the Explorer";
    original_pc.condition[COND_DRUNK] = 10;
    original_pc.condition[COND_HUNGER] = 0;
    original_pc.bounty = 20;
    original_pc.sac = 50;
    original_pc.debit_level = 4;
    original_pc.learned[0] = 90;
    original_pc.old_learned[0] = 99;
    original.carrying = &item;
    item.pIndexData = &item_index;
    item.carried_by = &original;
    item.wear_loc = WEAR_BODY;
    draft.pcdata = &draft_pc;
    draft.race = race_lookup("elf");
    draft.class = class_lookup("mage");
    draft_pc.points = 40;
    draft_pc.old_class = draft.class;
    draft_pc.surname = "Newname";
    draft_pc.learned[0] = 80;
    draft_pc.learned[skill_lookup("recall")] = 50;
    if (mode == 8 || mode == 9) {
        original_pc.birthsign = BIRTHSIGN_WINTER;
        original_pc.birth_hp_bonus = 51;
        original.max_hit = 251;
        draft_pc.birthsign = mode == 8 ? BIRTHSIGN_WINTER : BIRTHSIGN_BATTLE;
    }
    BANK_SNAPSHOT snapshot;
    if (!recreate_prepare(&snapshot, &original, &draft)) {
        return false;
    }
    CHAR_DATA *candidate = &snapshot.character;
    int old_rate = exp_per_level(&original, original_pc.points);
    bool result;
    switch (mode) {
    case 0:
        result = candidate->level == 1 && candidate->race == draft.race && candidate->class == draft.class &&
                 candidate->exp == original.exp + 26 * old_rate;
        break;
    case 1:
        result = candidate->id == original.id && candidate->played == original.played &&
                 candidate->pcdata->created_date == original_pc.created_date &&
                 candidate->pcdata->title == original_pc.title && candidate->pcdata->surname == draft_pc.surname;
        break;
    case 2:
        result = candidate->pcdata->learned[0] == 80 && candidate->pcdata->old_learned[0] == 0 &&
                 candidate->pcdata->debit_level == 0 && candidate->practice == 5 && candidate->train == 4;
        break;
    case 3:
        result = candidate->trust == 0 && candidate->kit == 0 && candidate->pcdata->bounty == 0 &&
                 candidate->pcdata->sac == 0 && candidate->pcdata->condition[COND_DRUNK] == 0 &&
                 candidate->pcdata->condition[COND_HUNGER] == 48 && !IS_SET(candidate->act, PLR_VAMP | PLR_KILLER) &&
                 IS_SET(candidate->act, PLR_AUTOLOOT);
        break;
    case 7:
        result = candidate->pcdata->learned[skill_lookup("recall")] == 1;
        break;
    case 8:
        result = candidate->pcdata->birthsign == BIRTHSIGN_WINTER && candidate->max_hit == 21 &&
                 candidate->pcdata->perm_hit == 20;
        break;
    case 9:
        result = candidate->pcdata->birthsign == BIRTHSIGN_BATTLE && candidate->max_hit == 20 &&
                 candidate->pcdata->perm_hit == 20;
        break;
    case 6: {
        char preview[4096];
        result = recreate_preview(preview, sizeof(preview), &original, &draft) &&
                 strstr(preview, "Recreation preview") && strstr(preview, "remort refund") &&
                 strstr(preview, "Debit levels forfeited: 4") && strstr(preview, "irreversible");
        break;
    }
    case 4:
        result = candidate->gold == 0 && candidate->vault_gold == 70 && candidate->carrying == NULL &&
                 candidate->vault && candidate->vault->wear_loc == WEAR_NONE;
        break;
    default:
        result = original.level == 51 && original.exp == 51000 && original.trust == 60 && original.gold == 70 &&
                 original.carrying == &item && item.wear_loc == WEAR_BODY && original_pc.learned[0] == 90 &&
                 original_pc.old_learned[0] == 99 && original_pc.debit_level == 4;
        break;
    }
    bank_snapshot_free(&snapshot);
    return result;
}

static bool recreation_suspension_case(int mode) {
    AREA_DATA area = {0};
    ROOM_INDEX_DATA room = {0}, pet_room = {0};
    CHAR_DATA original = {0}, pet = {0}, other = {0};
    OBJ_DATA light = {0};
    CHAR_DATA *previous = char_list;
    area.nplayer = 1;
    room.area = &area;
    room.people = &original;
    room.light = 1;
    pet_room.area = &area;
    pet_room.people = &pet;
    original.in_room = &room;
    original.pet = &pet;
    original.carrying = &light;
    original.next = &pet;
    light.wear_loc = WEAR_LIGHT;
    light.item_type = ITEM_LIGHT;
    light.value[2] = 2;
    pet.act = ACT_IS_NPC;
    pet.in_room = &pet_room;
    pet.master = &original;
    pet.next = &other;
    char_list = &original;
    if (mode == 2) {
        other.qchar = &original;
    }
    bool suspended = recreate_suspend(&original);
    bool result;
    if (mode == 0) {
        result = suspended && char_list == &other && !room.people && !pet_room.people && area.nplayer == 0 &&
                 room.light == 0 && original.recreation_suspended && pet.recreation_suspended;
    } else if (mode == 1) {
        recreate_resume(&original);
        result = suspended && char_list == &pet && pet.next == &original && original.next == &other &&
                 room.people == &original && pet_room.people == &pet && area.nplayer == 1 && room.light == 1 &&
                 !original.recreation_suspended && !pet.recreation_suspended;
    } else {
        result = !suspended && char_list == &original && room.people == &original && pet_room.people == &pet &&
                 area.nplayer == 1 && room.light == 1;
    }
    char_list = previous;
    return result;
}

static bool recreation_suspended_item_case(bool vault) {
    CHAR_DATA owner = {0};
    OBJ_DATA item = {0};
    OBJ_DATA *previous = object_list;
    owner.recreation_suspended = true;
    item.timer = 2;
    if (vault) {
        item.vault_owner = &owner;
    } else {
        item.carried_by = &owner;
    }
    object_list = &item;
    obj_update();
    object_list = previous;
    return item.timer == 2;
}

static bool old_practice_is_retired(void) {
    CHAR_DATA *ch = new_char();
    DESCRIPTOR_DATA *d = new_descriptor();
    ch->pcdata = new_pcdata();
    ch->desc = d;
    d->character = ch;
    d->outsize = 1024;
    d->outbuf = GC_MALLOC(d->outsize);
    d->outbuf[0] = '\0';
    ch->practice = 3;
    ch->pcdata->learned[0] = 1;
    ch->pcdata->old_learned[0] = 85;
    char argument[] = "-old recall";
    do_practice(ch, argument);
    bool result = ch->practice == 3 && ch->pcdata->learned[0] == 1 && ch->pcdata->old_learned[0] == 85 &&
                  strstr(d->outbuf, "can no longer be restored") != NULL;
    free_char(ch);
    free_descriptor(d);
    return result;
}

static bool clan_proficiency_is_retained(void) {
    CHAR_DATA ch = {0};
    PC_DATA pc = {0};
    ch.pcdata = &pc;
    pc.learned[0] = 73;
    remove_clan_skill(&ch, 0);
    add_clan_skill(&ch, 0);
    return pc.learned[0] == 73 && pc.old_learned[0] == 0;
}

static bool recreate_remort_roundtrip(void) {
    fflush(NULL);
    pid_t child = fork();
    if (child == 0) {
        if (!freopen("/dev/null", "w", stdout)) {
            _exit(1);
        }
        CHAR_DATA original = {0}, draft = {0};
        PC_DATA original_pc = {0}, draft_pc = {0};
        original.pcdata = &original_pc;
        original.name = "Remortfixture";
        original.race = race_lookup("human");
        original.class = class_lookup("warrior");
        original.level = LEVEL_HERO;
        original.act = PLR_VAMP;
        original_pc.points = 40;
        int rate = exp_per_level(&original, original_pc.points);
        original.exp = LEVEL_HERO * rate;
        draft.pcdata = &draft_pc;
        draft.race = original.race;
        draft.class = original.class;
        draft_pc.old_class = draft.class;
        draft_pc.points = 40;
        BANK_SNAPSHOT snapshot;
        if (!recreate_prepare(&snapshot, &original, &draft)) {
            _exit(1);
        }
        int experience = snapshot.character.exp;
        bank_snapshot_free(&snapshot);
        CHAR_DATA *player = new_char();
        player->pcdata = new_pcdata();
        player->name = str_dup("Remortfixture");
        player->race = original.race;
        player->class = original.class;
        player->pcdata->points = 40;
        player->level = 1;
        player->exp = experience;
        player->position = POS_STANDING;
        for (int i = 0; i < MAX_STATS; i++) {
            player->perm_stat[i] = 10;
        }
        AREA_DATA area = {0};
        ROOM_INDEX_DATA room = {0};
        room.area = &area;
        room.people = player;
        player->in_room = &room;
        char_list = player;
        for (int i = 0; i < 55 && player->level < LEVEL_HERO; i++) {
            do_level(player, "");
        }
        if (player->level != LEVEL_HERO) {
            _exit(1);
        }
        bank_save_test_active = true;
        bank_save_test_success = true;
        bank_save_test_calls = 0;
        char remort[] = "garou";
        do_remort(player, remort);
        if (bank_save_test_calls != 1 || bank_save_test_candidate.level != 25 ||
            bank_save_test_candidate.exp != LEVEL_HERO * rate) {
            _exit(1);
        }
        CHAR_DATA *returned = new_char();
        returned->pcdata = new_pcdata();
        returned->name = str_dup("Remortfixture");
        returned->race = original.race;
        returned->class = original.class;
        returned->pcdata->points = 40;
        returned->level = bank_save_test_candidate.level;
        returned->exp = bank_save_test_candidate.exp;
        returned->act = bank_save_test_candidate.act;
        for (int i = 0; i < MAX_STATS; i++) {
            returned->perm_stat[i] = 10;
        }
        for (int i = 0; i < 26; i++) {
            do_level(returned, "");
        }
        _exit(returned->level == LEVEL_HERO && returned->exp == LEVEL_HERO * rate ? 0 : 1);
    }
    int status;
    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static bool clear_highlander_case(bool save_succeeds) {
    CHAR_DATA immortal = {0}, target = {0};
    PC_DATA immortal_pc = {0}, target_pc = {0};
    DESCRIPTOR_DATA descriptor = {0};
    AREA_DATA area = {0};
    ROOM_INDEX_DATA room = {0};
    CHAR_DATA *previous = char_list;
    immortal.name = "Immortal";
    immortal.level = 60;
    immortal.pcdata = &immortal_pc;
    immortal.desc = &descriptor;
    immortal.in_room = &room;
    descriptor.character = &immortal;
    descriptor.outsize = 2048;
    descriptor.outbuf = GC_MALLOC(descriptor.outsize);
    descriptor.outbuf[0] = '\0';
    target.name = "Target";
    target.level = 50;
    target.pcdata = &target_pc;
    target.in_room = &room;
    target.mhs = MHS_HIGHLANDER;
    target_pc.highlander_data[ALL_KILLS] = 2;
    target_pc.perm_hit = target.max_hit = 220;
    target_pc.perm_mana = target.max_mana = 300;
    target_pc.perm_move = target.max_move = 300;
    room.area = &area;
    room.light = 1;
    room.people = &target;
    target.next_in_room = &immortal;
    target.next = &immortal;
    char_list = &target;
    bank_save_test_active = true;
    bank_save_test_success = save_succeeds;
    bank_save_test_real = false;
    bank_save_test_calls = 0;
    char argument[] = "Target clear";
    do_highlander(&immortal, argument);
    bool result =
        bank_save_test_calls == 1 && (save_succeeds ? !IS_SET(target.mhs, MHS_HIGHLANDER) && target_pc.perm_hit == 20
                                                    : IS_SET(target.mhs, MHS_HIGHLANDER) && target_pc.perm_hit == 220);
    bank_save_test_active = false;
    char_list = previous;
    GC_FREE(descriptor.outbuf);
    return result;
}

static void run_recreate_tests(void) {
    ok(clear_highlander_case(true), "an immortal can clear and save a stale Highlander flag");
    ok(clear_highlander_case(false), "a failed Highlander save restores the original flag and stats");
    ok(recreate_remort_roundtrip(), "recreated remorts can regain level 51, remort, and regain level 51 again");
    ok(old_practice_is_retired(), "practice cannot restore pre-pfresh skill proficiency");
    ok(clan_proficiency_is_retained(), "clan skill proficiency remains restorable when clan access returns");
    ok(recreation_suspension_case(0), "recreation suspends the player and a remote pet outside the world");
    ok(recreation_suspension_case(1), "cancelling suspension restores rooms, player count, and light");
    ok(recreation_suspension_case(2), "recreation does not suspend a character referenced by another mobile");
    ok(recreation_suspended_item_case(false), "carried item timers pause during recreation");
    ok(recreation_suspended_item_case(true), "vault item timers pause during recreation");
    ok(recreate_candidate_case(0), "recreation candidate uses the new build and refunds remort experience");
    ok(recreate_candidate_case(1), "recreation candidate preserves identity and history but chooses a surname");
    ok(recreate_candidate_case(2), "recreation candidate preserves chosen proficiency and resets advancement");
    ok(recreate_candidate_case(3), "recreation candidate removes remort, penalties, kit, and immortal trust");
    ok(recreate_candidate_case(4), "recreation candidate deposits carried possessions");
    ok(recreate_candidate_case(5), "preparing recreation does not change the original character");
    ok(recreate_candidate_case(6), "recreation preview shows experience, forfeiture, and irreversible confirmation");
    ok(recreate_candidate_case(7), "recreation resets other learned skills to one percent");
    ok(recreate_candidate_case(8), "recreation retains the birthsign and recalculates its level-one resource bonus");
    ok(recreate_candidate_case(9), "recreation applies a new birthsign and removes the previous resource bonus");
    CHAR_DATA ch = {0};
    PC_DATA pc = {0};
    DESCRIPTOR_DATA descriptor = {0};
    CLAN_DATA clan = {0};
    CLAN_CHAR member = {0};
    CLAN_CHAR other = {0};
    ch.pcdata = &pc;
    ch.desc = &descriptor;
    ch.level = 10;
    descriptor.character = &ch;
    descriptor.connected = CON_PLAYING;
    ch.name = "Draftfixture";
    ch.id = 99;
    pc.birthsign = BIRTHSIGN_DRAGON;
    CHAR_DATA *draft = recreate_new_draft(&ch);
    ok(draft && draft != &ch && draft->pcdata != &pc && draft->gen_data && draft->gen_data->bonus_points == 50 &&
           draft->id == ch.id && strcmp(draft->name, ch.name) == 0,
       "recreation starts with a separate creation draft for the same identity");
    ok(draft && draft->pcdata->birthsign == BIRTHSIGN_NONE, "recreation draft starts without a birthsign");
    if (draft) {
        free_char(draft);
    }
    ok(recreate_eligibility(&ch) == RECREATE_READY, "an ordinary player may begin recreation");
    ch.act = PLR_FREEZE;
    ok(recreate_eligibility(&ch) == RECREATE_RESTRICTED, "frozen characters cannot recreate");
    ch.act = PLR_DENY;
    ok(recreate_eligibility(&ch) == RECREATE_RESTRICTED, "denied characters cannot recreate");
    ch.act = PLR_RECLASS;
    ok(recreate_eligibility(&ch) == RECREATE_PENDING_RECLASS, "pending reclass prevents recreation");
    ch.act = 0;
    ch.mhs = MHS_GLADIATOR;
    ok(recreate_eligibility(&ch) == RECREATE_IN_COMBAT_OR_EVENT, "gladiator participation prevents recreation");
    ch.mhs = MHS_HIGHLANDER;
    ok(recreate_eligibility(&ch) == RECREATE_IN_COMBAT_OR_EVENT, "Highlander participation prevents recreation");
    ch.mhs = MHS_SHAPESHIFTED;
    ok(recreate_eligibility(&ch) == RECREATE_TRANSFORMED, "a shapeshifted character must return to normal first");
    ch.mhs = MHS_OLD_RECLASS;
    ok(recreate_eligibility(&ch) == RECREATE_READY, "a legacy reclass entitlement does not prevent recreation");
    ch.mhs = 0;
    ch.fighting = &ch;
    ok(recreate_eligibility(&ch) == RECREATE_IN_COMBAT_OR_EVENT, "combat prevents recreation");
    ch.fighting = NULL;
    pc.debit_level = 1;
    ok(recreate_eligibility(&ch) == RECREATE_DEBIT_LEVELS, "spendable debit levels prevent recreation");
    ch.level = LEVEL_HERO;
    ok(recreate_eligibility(&ch) == RECREATE_READY, "capped characters may choose to forfeit debit levels");
    pc.debit_level = 0;
    pc.clan_info = &member;
    member.clan = &clan;
    clan.members = &member;
    member.rank = MAX_RANK;
    ok(recreate_eligibility(&ch) == RECREATE_CLAN_LEADER, "clan leaders must transfer leadership before recreation");
    member.rank = 1;
    ok(recreate_eligibility(&ch) == RECREATE_LAST_CLAN_MEMBER,
       "the last member must disband their clan before recreation");
    member.next = &other;
    ok(recreate_eligibility(&ch) == RECREATE_READY, "other clan members may recreate");
    member.next = NULL;
    clan.members = &other;
    ok(recreate_eligibility(&ch) == RECREATE_INVALID_CLAN, "inconsistent clan membership prevents recreation");
    clan.members = &member;
    clan.default_clan = CLAN_LONER;
    ok(recreate_eligibility(&ch) == RECREATE_READY, "the last loner may recreate");
    descriptor.original = &ch;
    ok(recreate_eligibility(&ch) == RECREATE_BAD_SESSION, "switched sessions cannot begin recreation");
    descriptor.original = NULL;
    CHAR_DATA draft_character = {0};
    descriptor.character = &draft_character;
    descriptor.recreate_original = &ch;
    descriptor.recreate_creation = true;
    descriptor.connected = CON_RECREATE_CONFIRM;
    ok(recreate_eligibility(&ch) == RECREATE_READY, "recreation eligibility can be rechecked at confirmation");

    int experience = -1;
    ok(recreate_experience(51000, 1000, false, &experience) && experience == 51000,
       "recreation preserves a non-remort's experience");
    ok(recreate_experience(51000, 1000, true, &experience) && experience == 77000,
       "recreation refunds the 26 levels lost to remorting");
    ok(recreate_experience(51250, 1000, true, &experience) && experience == 77250,
       "recreation retains experience beyond a remort's level threshold");
    experience = -1;
    ok(!recreate_experience(INT_MAX, 1000, true, &experience) && experience == -1,
       "recreation rejects an unrepresentable remort refund without changing the result");
    ok(recreate_qualifying_level(77000, 1000) == 51,
       "recreation preview limits the qualifying level to the mortal cap");
    ok(recreate_qualifying_level(10000, 2000) == 5, "recreation preview uses the new build's experience rate");
    ok(recreate_qualifying_level(1000, 2000) == 1,
       "recreation preview starts at level one even with insufficient experience");
}
