#pragma once

/* Hall pricing */

struct hall_pricing {
    sh_int point_cost;
    sh_int egg_cost;
    sh_int value;
};

extern const struct hall_pricing price_table[];
extern const struct str_app_type str_app[26];
extern const struct int_app_type int_app[26];
extern const struct wis_app_type wis_app[26];
extern const struct dex_app_type dex_app[26];
extern const struct con_app_type con_app[26];
extern const struct agt_app_type agt_app[26];
extern const struct end_app_type end_app[26];
extern const struct soc_app_type soc_app[26];

extern const struct improve_type improve_table[];
extern const struct kit_type kit_table[];
extern const struct class_type class_table[MAX_CLASS];
extern const struct deity_type deity_table[];
extern const struct weapon_type weapon_table[];
extern const struct item_type item_table[];
extern const struct wiznet_type wiznet_table[];
extern const struct pnet_type pnet_table[];
extern const struct attack_type attack_table[];
extern const struct race_type race_table[];
extern const struct pc_race_type pc_race_table[];
extern const struct material_type material_table[];
extern const struct liq_type liq_table[];
