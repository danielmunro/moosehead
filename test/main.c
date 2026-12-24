#include <tap.h>
#include "../src/types.h"
#include "creation_test.c"
#include "directions_test.c"
#include "account_test.c"
#include "account_login_test.c"
#include "bank_test.c"
#include "clan_test.c"
#include "remort_test.c"
#include "recreate_test.c"
#include "recreate_journal_test.c"
#include "recreate_crash_test.c"
#include "account_session_test.c"
#include "reconnect_test.c"
#include "password_command_test.c"
#include "http_visibility_test.c"
#include "db_test.c"
#include "deployment_note_test.c"
#include "dns_test.c"
#include "save_test.c"
#include "handoff_test.c"
#include "fight_test.c"
#include "handler_test.c"
#include "input_test.c"
#include "pager_test.c"
#include "skills_test.c"
#include "act_obj_test.c"
#include "act_info_test.c"
#include "http_test.c"

int main(int argc, char **argv) {
    plan(NO_PLAN);

    run_creation_tests();
    run_directions_tests();
    run_account_tests();
    run_account_login_tests();
    run_bank_tests();
    run_clan_tests();
    run_remort_tests();
    run_recreate_tests();
    run_recreate_journal_tests();
    run_recreate_crash_tests();
    run_account_session_tests();
    run_reconnect_tests();
    run_password_command_tests();
    run_http_visibility_tests();
    run_db_tests();
    run_deployment_note_tests();
    run_dns_tests();
    run_save_tests();
    run_handoff_tests();
    run_fight_tests();
    run_handler_tests();
    run_input_tests();
    run_pager_tests();
    run_skills_tests();
    run_act_obj_tests();
    run_act_info_tests();
    run_http_tests();

    done_testing();
}
