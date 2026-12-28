// Settings the game needs before it reads Config.con: a copy of the cvar's value in the registry, for the next start.
#pragma once

struct EarlySetting {
    const char* name; int value;                      // value: -1 = not read yet
    int get();                                        // 0 if nothing was saved
    void set(int v);
};
