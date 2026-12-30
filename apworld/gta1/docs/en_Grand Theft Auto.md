# Grand Theft Auto

The original GTA from 1997. See the setup guide.

## Goal

Complete any `levels_to_complete` of the six levels.

## What is randomized?

The shuffled crate contents go into the item pool.  
One random level is open from the start, the others need an access item.
  
If missions are locked and that level has no crates or kill frenzies as checks (reward crates don't count),  
you also start with one or more of its mission items.

## Locations

- **Crates**: always spawning breakable crates
- **Reward crates**: crates that spawm during or after missions
- **Frenzy reward crates**: 25 crates that spawn once all kill frenzies of a level are passed (only in San Andreas and Vice City)
- **Missions**: every passed mission
- **Kill frenzies**: every passed kill frenzy
- **Level Complete**: reaching the level exit.
  - The exit opens after `missions_per_level` missions of the level instead of the score target.

`location_percentages` sets how many percentages of each type are checks.

- The checks are picked at random from all six levels together, so some levels can have more than others.
- A type you leave out stays at 100. With 0, none of that type are checks.
- Crates that are no check keep their normal content. Missions and kill frenzies that are no check can still be played but send nothing.
- Only missions that are checks count for the level exit.

`mission_lock` locks the missions of each level until you have the item.

- `level_key`: one "Liberty City 1 Missions" item opens all missions of the level.
- `progressive`: each "Liberty City 1 Mission Pass" unlocks the next mission of the level.
- `per_mission`: each "Liberty City 1: Mission X Unlock" activates the phone/car/trigger for that mission.

With `progressive` and `per_mission`, missions that are no check are never locked.

`district_lock` locks the crate and kill frenzy checks of each district until you have its item. 
One random district of the start level is open from the start.

- `per_city`: "Liberty City: Kings" opens Kings in both Liberty City levels.
- `per_level`: "Liberty City 1: Kings" opens it in one level.

The map and minimap mark show active checks as squares: yellow = missions, brown = crates, red = kill frenzies

## Items

- **Level access**: one item per level
- **Mission keys, passes or unlocks** with `mission_lock`
- **Districts** with `district_lock`
- **Crate contents**: weapon ammo, armour, multipliers, get-out-of-jail-free keys, bribes, extra lives, speed up
- **Cash**: filler, adds 100 to 10000 points to your score

Received crate items wait in your inventory and are used when needed:
- weapons at 10 ammo or less
- armour when it runs out, 
- an extra life on your last life, 
- a bribe from two cops on
- a jail card when you have none, 
- a multiplier in its level

Keys 1-8 refill a weapon or use one item immediately:
pistol, machine gun, rocket launcher, flamethrower, armour, jail card, bribe, extra life (`[Keys]` in `GTA1Plus.ini`)

## Notes

- Saves are kept per seed and slot. To play another room, restart the game.
