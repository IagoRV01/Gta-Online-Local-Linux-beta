// Start screen shown once when the game finishes loading: STORY MODE or GTA LOCAL ONLINE.
// Replaces Rockstar's landing page (which runs before ScriptHookV scripts exist and whose GTA Online
// entry leads to the official service). There is deliberately no official-Online option here.
// Background: a slow aerial orbit over Los Santos. Keyboard, mouse and gamepad all work.
#pragma once
#include <functional>
#include <string>
#include "common/character.h"

namespace startup {

enum class Choice { Story, LocalOnline };

struct Info {
    std::string characterName;   // empty = no character yet ("Create your character")
    const character::Character *character = nullptr;   // the saved one: shown on the GTA ONLINE tab, with its stats
    std::string server;                       // the Server row: "Home network", "Invite"
    std::function<std::string()> serverText;  // the line under the stats, read every frame (the invite's connection changes)
    // The two rows under "Play": another server, and a new invite code from the clipboard. They change this Info (another
    // server has another character) and return what to tell the player, "" = nothing.
    std::function<std::string(Info &)> switchServer, pasteInvite;
    bool straight = false;                    // from the launcher: it goes in by itself once `ready` (the invite's way is open)
    std::function<bool()> ready;
    std::function<std::string()> portrait;    // where the character's picture for the launcher goes
};

// Blocks until the player chooses. Leaves the screen faded OUT when LocalOnline is chosen (the
// session switch fades in itself) and faded IN for Story.
Choice Run(Info info);

}  // namespace startup
