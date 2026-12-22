# Moosehead immortal guide

This is a starting guide for someone new to being an immortal on Moosehead. It describes the current code and proposes practical operating habits; it is not a replacement for a staff policy set by the game owner. Command levels below are the defaults in the game command table. Trust and immortal command groups can change access, and individual commands may impose additional checks. Use `wizhelp` to see commands available to your character and `help <command>` for in-game details, keeping in mind that some help text predates the current deployment.

The guide is based on source review, not a complete playtest of every command. Practice on a separate test instance with test characters before changing the live game.

## Your first session

1. Log in with your immortal character. Run `wizhelp` and `help immortal` to get oriented. The in-game `help commandments` contains the former game's immortal rules; see the policy discussion below before treating every detail as current.
2. Use `wiznet on`, `wiznet show`, and `wiznet status` to inspect staff notifications. `wiznet <field>` toggles a listed category. `immtalk <message>` or `: <message>` sends a message on the immortal channel.
3. Learn `goto`, `holylight`, `invis`, and `incognito` in a test area. These affect what you can see, where you go, and what others can see; they are not substitutes for checking your surroundings before acting.
4. When available, practice looking things up with `vnum` and inspecting them with `stat` before using commands that modify the world.
5. Agree with the owner on what you are authorized to do, how to record interventions, and when to ask another staff member.

## Levels, trust, and permissions

The game defines a maximum level of 60. Level 51 is hero; level 52 and above are immortal according to `IS_IMMORTAL`, which uses **trust**, not just the character's level. The names below are labels in the command header; the header itself uses different labels for level 52, so don't assume a title is a formal job description.

| Level | Header label | Examples of default command access |
| --- | --- | --- |
| 51 | Hero | Mortal cap / hero threshold; not an immortal by level alone. |
| 52 | Avatar / angel | `goto`, `holylight`, `invis`, `incognito`, `wiznet`, `immtalk`. |
| 53 | Angel | `stat`, `vnum`, room `echo`, `gnote`. |
| 54 | Demigod | `at`. |
| 55 | Immortal | `load`, `purge`, `restore`, `transfer`, `switch`, `return`, `reward`, gladiator controls. |
| 56 | God | No distinct set of examples is implied by this label. |
| 57 | Deity | `set`, `force`, `snoop`, `deny`, `disconnect`, `freeze` is already available at 55. |
| 58 | Supreme being | Some command-specific higher-trust options. |
| 59 | Creator | `advance`, `rename`, `ban`, `permban`, `wizlock`, `newlock`, `reboot`, `shutdown`, `icg`. |
| 60 | Implementor | `trust` and other highest-trust tools. |

The authoritative definitions are in [game.h](../src/game.h), [interp.h](../src/interp.h), and the command table in [interp.c](../src/interp.c). Some immortal commands are listed outside the section labeled "Immortal commands."

**Level and trust are different.** `advance <character> <level>` changes a character's actual level; it requires an online target and cannot advance above the caller's trust. Lowering a level resets and rebuilds character progression, so it is not a harmless way to test access. `trust <character> <level>` sets an online character's trust, affecting permissions without the same level progression; `trust <character> 0` resets the override. High trust can make a mortal character count as an immortal for checks using `IS_IMMORTAL`. See `do_advance` and `do_trust` in [act_wiz.c](../src/act_wiz.c).

**Immortal command groups (ICGs)** can grant selected commands independently of their normal level. The groups are `admin`, `builder`, `judge`, and `quest`; `icg <character> group <group>` assigns one group, while `icg <character> command <command>` and `icg <character> remove <command>` manage individually assignable commands. Only commands in the [ICG table](../src/tables.c) are individually assignable. Group membership does not erase extra command bits or replace checks inside each command. Builder treatment differs in an OLC build. Review the actual permissions before granting them and save the affected character after changes.

## Moving and observing

| Command | What it does | Practice |
| --- | --- | --- |
| `goto <location>` | Move yourself to a room or other location recognized by the game. | Check where you are going; player rooms can be private. |
| `at <location> <command>` | Run a command at another location. | This can change the remote room even though you return afterward. |
| `holylight` | Toggle enhanced visibility. | It changes what you can see, not the world's lighting for players. |
| `invis [level]` / `wizinvis [level]` | Toggle or set immortal invisibility. | Without an argument, the command toggles it; other staff with sufficient trust may still see you. |
| `incognito [level]` | Toggle or set a separate presence-concealment level. | It is distinct from invisibility; test what each observer can see. |
| `vnum mob <name>`, `vnum obj <name>`, `vnum <number>` | Find prototype identifiers. | A vnum identifies a prototype; it is not necessarily a particular live mob or item. |
| `stat room [number]`, `stat mob <name>`, `stat obj <name>` | Inspect a room, character/mob, or object. | Prefer inspection before intervention. |
| `mwhere <name>`, `owhere <name>` | Find matching live mobs or objects. | Check help for exact search behavior. |
| `switch <mob>` / `return` | Control an NPC and return to your own body. | Remember to `return`; avoid using a mob to affect players without an agreed purpose. |

A vnum is a numeric world identifier. Mobs and objects are instantiated from prototypes; a live instance can have different state from its prototype. A room number identifies a room in the loaded world. `dispvnum` can help display identifiers.

## Helping players and moderating

Start by talking to the player and inspecting the situation. Record what happened, which character was affected, what you observed, and any intervention. If an action changes character state or could affect another player's experience, agree on the remedy and scope first. Test uncertain remedies elsewhere and take an appropriate backup before manual file changes.

- `transfer <character> [location]` moves a character; without a destination it uses your room. `transfer all` exists and is much broader. Confirm both the target and destination; moving a player can expose them to combat or disrupt an activity.
- `restore <character>` restores character resources; broad forms exist. `peace` stops fighting in the room. Both affect gameplay and can alter outcomes, so use them intentionally.
- `freeze`, `deny`, `disconnect`, channel restrictions such as `nochannels`, and site-level `ban` / `permban` have different effects. A disconnect is not a ban. A site ban can affect other people sharing an address. Check command help, target, scope, and reversibility before acting; coordinate enforcement and document the reason.
- `snoop` exposes another player's input and output. `log` and `sockets` can also expose sensitive operational information. Limit access and use to a legitimate staff purpose, and agree on a privacy policy. Do not ask players to send passwords or verification codes.
- `rename <old> <new>` changes an online character's name. Account-owned renames also update account ownership; confirm the character and new name with the player. Check dependent systems and logs if something looks wrong.
- `reward <character> <XP>` and `spreward <character> <skill points>` grant or remove amounts; available ranges depend on trust, and broad `all` forms exist for sufficiently trusted staff. Agree on reward policy and amounts before using them.
- `set`, `force`, `load`, `clone`, `purge`, and `slay` can change or destroy gameplay state. `purge` with no argument removes eligible NPCs and room objects; targeted purge can affect a player. `force` can make characters perform commands. Avoid broad forms during routine investigation.

Many privileged commands are marked `LOG_ALWAYS` in the command table. This is useful for accountability, but don't assume logs capture every relevant action or constitute a complete audit trail.

## Systems players may ask about

- **Accounts:** `@signup` verifies email, `@account` signs in, and `@recover` starts email-based password recovery. Players can create or claim characters from the account menu; a claim requires the existing character password and an unconnected, unclaimed character. `camp` returns an account player to character selection. Unclaimed characters can still use legacy login. Multiple characters on one account may be connected simultaneously; the same character cannot play twice. Account password recovery disconnects other authenticated sessions. See [accounts-plan.md](accounts-plan.md).
- **Clans and halls:** Eligible players can use `establish <name>` followed by `establish <name> create`. The code requires level 5, a 3–8 character name, and an eligible location; other eligibility restrictions apply. New clans normally have an initiation merit requirement. Leaders can set clan type and color. The code says `rebel` is not functional, so don't promise a working clan-splitting flow without testing. Hall and item editing are separate systems; consult their help and verify permissions before advising players. See [clan.c](../src/clan.c) and [live_edit.c](../src/live_edit.c).
- **Quests and notes:** `quest` is a player communication channel; the game also has quest mechanics and quest notes. Don't assume every use of "quest" refers to the same system. `inote`, `onote`, `cnote`, `qnote`, and immortal `gnote` use different note categories. Check intended audience before posting.
- **Gladiator events:** Staff with access can use `startgladiator`, `endgladiator`, `skipbet`, and `removegladiator`; players have `gladiator` and status commands. `startgladiator` has separate singles and team modes, minimum time and level checks, and an unfinished assigned-teams mode. Rehearse on a test server; see [gladiator.c](../src/gladiator.c).
- **Character progression:** `reclass` and `remort` are player systems with their own requirements and effects. Check current help and code before promising restoration, changing levels, or adjusting XP and skill points. `bounty`, deities, sacrifice points, clan merit, and player combat also have their own rules and interactions.

## Building and server operations

The source supports a separate OLC build and live-editing systems. The `edit` command is conditional on `OLC_VERSION`; don't assume an OLC command is available on the game instance. `syncarea` and `synchelps` move content from OLC to the game in the applicable build, and their permissions differ by build. In particular, `synchelps` replaces the live help file from the OLC copy: check both copies and take a backup before using it. Treat area changes, resets, item creation, and help sync as content deployments with review and testing.

The game runs behind a proxy on Lightsail. Normal game updates use `bin/deploy.sh <version>`; it coordinates player saves and reconnects, but the world resets, and players in login or creation must start that flow again. A proxy restart disconnects clients. Consult [Lightsail deployment guide](../deploy/lightsail/README.md) for the full handoff, failure recovery, and backup procedures.

`reboot` and `shutdown` are in-game commands, not the normal deployment path. The old help describes a historical startup script; the current Kubernetes deployment has different restart behavior. Both commands close connections, so coordinate operational actions with the owner and use the documented deploy process for updates. Do not assume a Kubernetes restart preserves unsaved state or works like copyover.

## Conduct: historical rules and decisions to make

The existing in-game `help commandments` says immortals should not kill or unfairly assist mortals, use powers to benefit their own mortal characters, hand out free equipment, interfere with another immortal's punishment, or use reboot. It also describes limitations on quest prizes. These are useful evidence of the former game's expectations, but the owner should decide which rules apply now and update the in-game help accordingly. Other old help contains policies that may conflict with current decisions, such as the current allowance for multiple characters per account.

A reasonable starting practice is to be impartial, protect private information, avoid unapproved gameplay advantages, communicate interventions, and ask when authority is unclear. Those are recommendations, not additional code-enforced rules. In particular, the owner should establish policies for:

- Multiplay, PvP, staff alts, conflicts of interest, and use of immortal powers on mortal characters.
- When to observe, snoop, log, or disclose player information.
- Restoring lost items or progress, rewards, events, punishments, and appeals.
- Who may promote staff, assign ICGs, edit areas, sync help, deploy, or access backups.
- How to report bugs and incidents, and how to distinguish test characters and environments from live play.
