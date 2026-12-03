#pragma once
#include <stddef.h>

/// Repairs a .cue after its files were renamed.
///
/// People rename "Game.cue", "Game.bin", "Game.cdt" to "New.cue", "New.bin",
/// "New.cdt" but leave the names inside the .cue alone. The sheet then points
/// at files that no longer exist, so the .bin/.cdt show up as separate entries
/// and the .cue can't mount.
///
/// For every FILE / CDTEXTFILE whose file is missing, this takes the part of
/// the old names that came from the old base name (their common stem, e.g.
/// "Game" or "Game (Track ") and swaps in the .cue's own base name ("New").
/// The result is used only if every missing file is then found.
///
/// text/len: the .cue as read. cueBase: the .cue's name without ".cue".
/// exists(name, ctx): true if a file of that name is next to the .cue.
/// Writes the repaired sheet to out (NUL-terminated) and returns its length;
/// fixed gets the number of names changed. Returns -1 when nothing is missing,
/// or when it can't find a consistent fix (then nothing should be written).
int cueRepair_fix(const char* text, size_t len, const char* cueBase,
    bool (*exists)(const char* name, void* ctx), void* ctx,
    char* out, size_t outSize, int* fixed);
