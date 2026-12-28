# Birthsigns

Status: implemented for all 17 birthsigns. Automated tests cover selection, persistence, lifecycle changes, and representative effects. Balance still needs playtesting.

## Agreed direction

- New characters choose a birth month during creation. Existing characters may choose once in game.
- The choice is permanent.
- Bonuses and drawbacks should be relatively minor and must not change the attributes or advancement calculations used when leveling. A level-scaled HP bonus is an example of an alternative to increasing constitution.
- Birthsigns correspond to Moosehead's 17 months. Level intervals round down to whole intervals.

## Month concepts

The earlier numerical proposals are included as a starting point, not finalized effects. Your newer directions take precedence where they differ.

| Birth month | Current direction | Earlier proposal to consider |
| --- | --- | --- |
| Winter | +1 hitroll; +1 HP per level | Updated from +1 HP per 3 levels |
| The Winter Wolf | +1 hitroll; +2 movement per level | Updated from +1 movement per 2 levels |
| The Frost Giant | Minor cold resistance | +1 HP per 2 levels, in addition to resistance |
| The Old Forces | +1 casting level after the diminishing-returns curve | Earlier mana and saving throw bonuses moved to The Dark Shades |
| The Grand Struggle | +1 damroll per 15 levels; additionally +3 hitroll and +3 damroll while below 25% HP | Earlier flat +1 damroll and +1 HP per 3 levels; superseded by the current direction |
| The Spring | +15% HP, mana, and movement regeneration outdoors; at least +1 to each resource with positive regeneration | +1 HP and movement per 4 levels, originally unconditional |
| Nature | -12 armor class while outdoors | +1 HP and mana per 4 levels, originally unconditional |
| Futility | -1 saving throw per 12 levels | Earlier -1 per 15 levels; superseded by the current direction |
| The Dragon | 20% more gold and silver created in an NPC corpse when the killing blow is landed by a character with this birthsign | Earlier hitroll, damroll, and saving throw bonuses superseded |
| The Sun | Per 15 levels: -3 AC and -1 saving throw when good; +3 AC and +1 saving throw when neutral or evil | Earlier unconditional HP and mana bonuses superseded |
| The Heat | Minor fire resistance | +1 mana per 4 levels; +1 movement per 2 levels, originally without resistance |
| The Battle | +1 hitroll, +1 damroll, and -8 armor class | Earlier proposal: +1 hitroll and damroll |
| The Dark Shades | +1 mana per level; -1 saving throw | Earlier invisibility bonus superseded by the current direction |
| The Shadows | +5 percentage points to sneak and hide success chance, for skills the character knows | +1 movement per 4 levels; -5 armor class, originally unrelated to stealth |
| The Long Shadows | +5 percentage points to steal success chance for characters who know the skill; 10% chance of a second flee attempt after the normal attempts fail; existing restrictions apply | +1 hitroll; -5 armor class, originally unrelated to stealing |
| The Ancient Darkness | 25% chance to resist blindness or curse when the effect would otherwise apply; notify the player when the sign prevents it | +1 damroll; +1 mana per 2 levels, originally unrelated to blindness or curse |
| The Great Evil | Per 15 levels: +1 hitroll and +1 damroll when evil; -1 hitroll and -1 damroll when neutral or good | Earlier unconditional HP and saving throw bonuses superseded |

## Minor resistance

The Frost Giant grants minor cold resistance and the Heat grants minor fire resistance. Reduce matching damage by 10% after existing vulnerability is applied. This does not improve saving throws, scale with level, or stack with full resistance or immunity; racial vulnerability remains in effect. Integer division rounds the reduction down, so damage below 10 is unchanged.

The effect is calculated from the birthsign after the existing immunity, resistance, and vulnerability adjustment; it leaves spell saves unchanged. The damage calculation respects the existing gladiator experiment rules. Vulnerable casters' direct fire- and frost-shield self-damage also receives the matching minor resistance.

## Implementation notes

- **Outdoors:** Use the existing `IS_OUTSIDE` convention for Nature and The Spring: a room is outdoors when it does not have the `ROOM_INDOORS` flag. Calculate Nature's armor bonus from the current room so it changes as the character moves. Room flags, not sector type, determine eligibility; inspect area data for misleading flags.
- **Shadows:** Apply the bonus to the final success chance, after the existing hide calculation; it does not grant unlearned skills.
- **Success feedback:** For The Long Shadows, The Shadows, and other applicable bonuses, notify the player when the birthsign turns an otherwise failed check into a success, where feasible. Do not send the message when the check would have succeeded without the bonus. Ancient Darkness separately notifies the player when it prevents an effect.
- **Long Shadows flee:** After all six normal random exit attempts fail, roll a 10% chance for a second set of attempts. Preserve the usual movement and exit restrictions and the earlier restraint and aura of Cthon checks; do not bypass them or permit escape without a legal exit. Notify the player only if the retry actually succeeds. This is not a flat 10-percentage-point increase in overall escape chance.
- **Alignment signs:** Use the existing alignment thresholds (good at +350 or above; evil at -350 or below) and update effects immediately when alignment changes. Make penalties clear when choosing a sign.
- **Ancient Darkness:** Blindness and curse application paths include non-spell sources. Notify the player when the sign prevents an effect that would otherwise apply.
- **Dragon:** Increase NPC corpse coins when the character with this sign lands the killing blow; the resulting coins follow normal looting and splitting rules. Gold and silver bonuses each round down independently. The killer must be the character; a pet landing the killing blow does not qualify.

## Balance and remaining decisions

- Assess the signs across races, classes, levels, and play styles. In particular, existing fire or cold resistance makes a matching minor resistance redundant, while stealth and casting bonuses benefit only builds that use those abilities.
- The Spring grants at least one extra point to each resource whose normal regeneration is positive; it does not create regeneration where there is none.

## Comparative balance review

This is a formula-based review, not a combat simulation or playtest. Magnitudes vary with equipment, class, target, damage mix, terrain, and existing save and armor curves. Level examples assume whole 15- or 20-level intervals.

- **Old Forces:** +1 casting level is potentially strong: the usual spell-save calculation changes by about five percentage points per casting level before clamps and other effects, and some spells also scale their damage or duration. Other spells cap or ignore casting level; for example, blindness caps it at the caster's level. Compare it with Dark Shades, whose +51 maximum mana and -1 save at level 51 are useful but often smaller for an endgame caster.
- **Grand Struggle and Dragon:** Grand Struggle grants +3 damroll at level 51, plus +3 hitroll and +3 damroll below 25% HP. Dragon instead provides extra corpse coins on a qualifying killing blow; its value depends on mob wealth, who lands the blow, and whether the corpse is looted. Compare Grand Struggle against other combat signs during playtesting.
- **Futility vs. Sun:** At level 51 Futility gives -4 saves unconditionally; Sun gives a good character -3 saves and -9 AC, but imposes the reverse on other alignments. AC is weakened by integer division and diminishing-return curves.
- **Nature and Battle:** Nature's -12 AC works outdoors only; Battle's -8 AC is always active and includes +1 hitroll and damroll. Combat divides armor by ten before additional curves, so small armor bonuses can have no effect for a given armor value. Test actual hit chances before assigning either bonus more weight.
- **Great Evil:** At level 51, an evil character gains +3 hitroll and +3 damroll; other alignments lose both. This is stronger offensively than most of the unconditional options, but carries an explicit alignment risk. Make that tradeoff visible in selection.
- **Spring and Winter Wolf:** Spring improves three forms of recovery outdoors and its +1 minimum can exceed 15% for small positive gains; Winter Wolf provides +102 maximum movement and +1 hitroll at level 51. Their value depends heavily on movement costs, downtime, and outdoor access.
- **Frost Giant and Heat:** 10% damage reduction applies only to one damage type and does not stack with full resistance or immunity. Their value depends on encounters and may be zero for races already resistant to that element.
- **Shadows and Long Shadows:** Shadows improves two learned skills. Long Shadows improves stealing and can provide a second set of flee attempts after a normal failure. Its practical benefit depends on exits, movement restrictions, stealing restrictions, and target availability.
- **Ancient Darkness:** A 25% additional chance to avoid a blindness or curse effect that would otherwise land can be powerful in encounters where either is common but has no benefit elsewhere. Do not compare it to a flat 25-point save bonus: the roll applies only after other checks fail.

No balance changes are decided by this review. Playtest representative low-, mid-, and high-level builds and encounters, including races with existing resistances.
