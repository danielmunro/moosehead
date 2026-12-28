# Birthsigns

Status: implemented for all 17 birthsigns. Automated tests cover selection, persistence, lifecycle changes, and representative effects. Balance still needs playtesting.

## Agreed direction

- New characters choose a birth month during creation. Existing characters may choose once in game.
- The choice is permanent. The selection list warns when a race already has resistance that makes an elemental sign redundant.
- Bonuses and drawbacks should be relatively minor and must not change the attributes or advancement calculations used when leveling. A level-scaled HP bonus is an example of an alternative to increasing constitution.
- Birthsigns correspond to Moosehead's 17 months. Scaled bonuses and penalties start at level 1; subsequent steps follow the intervals described below.

## Month concepts

The earlier numerical proposals are included as a starting point, not finalized effects. Your newer directions take precedence where they differ.

| Birth month | Current direction | Earlier proposal to consider |
| --- | --- | --- |
| Winter | +1 hitroll; +1 HP per level | Updated from +1 HP per 3 levels |
| The Winter Wolf | +1 hitroll; +2 movement per level | Updated from +1 movement per 2 levels |
| The Frost Giant | Minor cold resistance | +1 HP per 2 levels, in addition to resistance |
| The Old Forces | +1 casting level after the diminishing-returns curve | Earlier mana and saving throw bonuses moved to The Dark Shades |
| The Grand Struggle | +1 damroll at level 1 and another at levels 15, 30, and 45; additionally +3 hitroll and +3 damroll while below 25% HP | Earlier flat +1 damroll and +1 HP per 3 levels; superseded by the current direction |
| The Spring | +15% HP, mana, and movement regeneration outdoors; at least +1 to each resource with positive regeneration | +1 HP and movement per 4 levels, originally unconditional |
| Nature | +1 hitroll, +1 damroll, and -12 armor class while outdoors | +1 HP and mana per 4 levels, originally unconditional |
| Futility | -1 saving throw at level 1, with another -1 at levels 15, 30, and 45 | Earlier -1 per 12 levels; superseded by the current direction |
| The Dragon | 20% more gold and silver created in an NPC corpse when the killing blow is landed by a character with this birthsign | Earlier hitroll, damroll, and saving throw bonuses superseded |
| The Sun | At level 1 and every 15 levels: -3 AC and -1 saving throw when good; +3 AC and +1 saving throw when neutral or evil | Earlier unconditional HP and mana bonuses superseded |
| The Heat | Minor fire resistance | +1 mana per 4 levels; +1 movement per 2 levels, originally without resistance |
| The Battle | +1 hitroll, +1 damroll, and -8 armor class | Earlier proposal: +1 hitroll and damroll |
| The Dark Shades | +2 mana per level; -1 saving throw | Earlier invisibility bonus superseded by the current direction |
| The Shadows | +5 percentage points to sneak and hide success chance, for skills the character knows | +1 movement per 4 levels; -5 armor class, originally unrelated to stealth |
| The Long Shadows | +5 percentage points to steal success chance for characters who know the skill; 25% chance of a second flee attempt after the normal attempts fail; existing restrictions apply | +1 hitroll; -5 armor class, originally unrelated to stealing |
| The Ancient Darkness | 25% chance to resist blindness or curse when the effect would otherwise apply; notify the player when the sign prevents it | +1 damroll; +1 mana per 2 levels, originally unrelated to blindness or curse |
| The Great Evil | At level 1 and every 15 levels: +1 hitroll and +1 damroll when evil; -1 hitroll and -1 damroll when neutral or good | Earlier unconditional HP and saving throw bonuses superseded |

## Minor resistance

The Frost Giant grants minor cold resistance and the Heat grants minor fire resistance. Reduce matching damage by 10% after existing vulnerability is applied. This does not improve saving throws, scale with level, or stack with full resistance or immunity; racial vulnerability remains in effect. Integer division rounds the reduction down, so damage below 10 is unchanged.

The effect is calculated from the birthsign after the existing immunity, resistance, and vulnerability adjustment; it leaves spell saves unchanged. The damage calculation respects the existing gladiator experiment rules. Vulnerable casters' direct fire- and frost-shield self-damage also receives the matching minor resistance.

## Implementation notes

- **Outdoors:** Use the existing `IS_OUTSIDE` convention for Nature and The Spring: a room is outdoors when it does not have the `ROOM_INDOORS` flag. Calculate Nature's armor bonus from the current room so it changes as the character moves. Room flags, not sector type, determine eligibility; inspect area data for misleading flags.
- **Shadows:** Apply the bonus to the final success chance, after the existing hide calculation; it does not grant unlearned skills.
- **Success feedback:** For The Long Shadows, The Shadows, and other applicable bonuses, notify the player when the birthsign turns an otherwise failed check into a success, where feasible. Do not send the message when the check would have succeeded without the bonus. Ancient Darkness separately notifies the player when it prevents an effect.
- **Long Shadows flee:** After all six normal random exit attempts fail, roll a 25% chance for a second set of attempts. Preserve the usual movement and exit restrictions and the earlier restraint and aura of Cthon checks; do not bypass them or permit escape without a legal exit. Notify the player only if the retry actually succeeds. This is not a flat 25-percentage-point increase in overall escape chance.
- **Alignment signs:** Use the existing alignment thresholds (good at +350 or above; evil at -350 or below) and update effects immediately when alignment changes. Make penalties clear when choosing a sign.
- **Ancient Darkness:** Blindness and curse application paths include non-spell sources. Notify the player when the sign prevents an effect that would otherwise apply.
- **Dragon:** Increase NPC corpse coins when the character with this sign lands the killing blow; the resulting coins follow normal looting and splitting rules. Calculate the bonus from the combined value of gold and silver, rounded down to a whole silver coin. The killer must be the character; a pet landing the killing blow does not qualify.

## Balance and remaining decisions

- Assess the signs across races, classes, levels, and play styles. In particular, existing fire or cold resistance makes a matching minor resistance redundant, while stealth and casting bonuses benefit only builds that use those abilities.
- The Spring grants at least one extra point to each resource whose normal regeneration is positive; it does not create regeneration where there is none.

## Comparative balance review

This is a formula-based assessment, not a live playtest. The local data is a potentially old snapshot; prototypes are not weighted by how often players fight them, and may include unspawned or noncombat mobs. Player records are not necessarily active or representative of current equipment.

- **Early levels:** Futility, Sun, Great Evil, and Grand Struggle receive their first level-scaled step at level 1. All four gain additional steps at levels 15, 30, and 45. Alignment penalties also apply from level 1.
- **Casting vs. saves:** Where a spell uses its full casting level and the target is not at a saving-throw cap, Old Forces can reduce the target's save chance by roughly 5–6 percentage points. Some spells cap or ignore casting level. Futility's -4 raw saves at level 51 are reduced by the existing save curves; in an approximate sample of 1,444 local level-51 player records, they improved the pre-clamp save calculation by an average of 2.4–2.7 points depending on class category. The estimate excludes magic-resistance effects and save caps.
- **Nature:** The +1 hitroll, +1 damroll, and -12 AC apply only outdoors. Nature now has the same outdoor hitroll and damroll as Battle, with -4 more AC; Battle also works indoors. The combat calculation divides armor by ten and applies class-specific curves. In the same approximate player sample, it produced no change in the piercing-armor step for about 43% of casters and hybrids, and 13% of melee characters, assuming everyone was awake and outdoors. The estimate uses saved armor and dexterity capped at 25; it does not model race-specific stat caps, refreshed equipment, or actual hit-chance caps.
- **Great Evil vs. Battle:** At level 51, a suitably aligned Great Evil character has +4 hitroll and +4 damroll; Battle gives +1 each and -8 AC without an alignment condition. An extra hitroll point can change a normal attack's hit chance by up to five percentage points, subject to weapon skill, rounding, and hit caps. Alignment is a real penalty if it changes, but a player who remains evil may rarely pay it.
- **Long Shadows:** After the change to a 25% retry, an otherwise unrestricted room with one open exit improves from about 66.5% to 72.1% overall escape chance (+5.6 percentage points); with two exits the improvement is about 2.0 points. This assumes independent, equally likely exit selections and no daze or movement restrictions. The bonus is smaller when normal fleeing is already reliable.
- **Dragon:** A sample of 2,606 modern mob prototypes from 128 files in the local game area list included 633 level-1–10 prototypes, of which 290 (45.8%) had zero configured wealth; among 357 level-41–51 prototypes, 148 (41.5%) had zero wealth. These include noncombat and unspawned prototypes. The corrected bonus uses the combined coin value, avoiding denomination rounding that could give nothing for four gold; drops worth less than five silver still round to zero. The benefit is shared when the coins are split and does not apply when a pet lands the killing blow.
- **Elemental signs:** Heat and Frost Giant prevent 10% of matching damage after vulnerability, and add nothing while the character has full resistance or immunity. Their effect on total damage depends on the encounter's damage mix. The list warns when racial resistance already makes one redundant, including faerie magic resistance.
- **Resources and recovery:** In the local level-51 snapshot, median maximum HP was 744 for 67 mages and 1,466 for 189 blademasters; median maximum mana was 1,030 for mages and 1,171.5 for 312 wizards. Winter's +51 HP is about 6.9% and 3.5% of those HP medians; Dark Shades' +102 mana is about 9.9% and 8.7% of those mana medians. The Spring's outdoor regeneration depends on recovery patterns; its +1 minimum is proportionally larger for small gains.
- **Ancient Darkness and stealth:** A 25% chance to block a blindness or curse that would otherwise land is conditional: if an effect would land 30% of the time, it reduces that to 22.5%, or 7.5 percentage points. Shadows improves learned sneak and hide attempts by five percentage points, but only when those skills are used. Long Shadows' theft benefit likewise depends on having and using steal.

These estimates show a meaningful spread, but do not establish a common value for survival, damage, magic, wealth, and utility. Playtest representative characters and encounters before declaring the signs balanced.
