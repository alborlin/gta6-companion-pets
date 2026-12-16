#pragma once

namespace cp {
// Dog-attack watcher (Numpad . toggles): logs what a game ped (aimed at, else the pet, else the closest
// ped) is doing — melee/grapple state, grapple style, its target, and which internal tasks are active —
// into companion-pets.log with a "watch:" prefix. Read-only: it never changes the game.
void watch_toggle();
void watch_tick();  // script thread
}  // namespace cp
