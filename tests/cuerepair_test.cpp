// cueRepair_fix: renamed BIN/CUE sets get their sheets fixed.
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <vector>
#include <string>
#include "../arm9/source/cueRepair.h"
static int pass, fails;
#define CHECK(c, ...) do { if (c) pass++; else { fails++; printf("  FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static std::vector<std::string> gFiles;
static bool exists(const char* n, void*) { for (auto& f : gFiles) if (!strcasecmp(f.c_str(), n)) return true; return false; }
static std::string fix(const char* cue, const char* base, int expectFixed)
{
    static char out[65536]; int fixed = -9;
    int r = cueRepair_fix(cue, strlen(cue), base, exists, nullptr, out, sizeof out, &fixed);
    if (expectFixed < 0) { CHECK(r < 0, "expected no repair, got %d", r); return ""; }
    CHECK(r >= 0 && fixed == expectFixed, "repair %d fixed %d (want %d)", r, fixed, expectFixed);
    return r >= 0 ? std::string(out, r) : "";
}
int main()
{
    // single file + CD-Text, the case from hardware
    gFiles = { "New Name.cue", "New Name.bin", "New Name.cdt" };
    std::string s = fix("CDTEXTFILE \"Disney icon princess.cdt\"\r\nFILE \"Disney icon princess.bin\" BINARY\r\n  TRACK 01 MODE2/2352\r\n    INDEX 01 00:00:00\r\n", "New Name", 2);
    CHECK(s == "CDTEXTFILE \"New Name.cdt\"\r\nFILE \"New Name.bin\" BINARY\r\n  TRACK 01 MODE2/2352\r\n    INDEX 01 00:00:00\r\n", "single: %s", s.c_str());
    // multi-track, Redump style
    gFiles = { "Cool.cue", "Cool (Track 1).bin", "Cool (Track 2).bin", "Cool (Track 10).bin" };
    s = fix("FILE \"Old Game (Track 1).bin\" BINARY\n TRACK 01 MODE1/2352\nFILE \"Old Game (Track 2).bin\" BINARY\n TRACK 02 AUDIO\nFILE \"Old Game (Track 10).bin\" BINARY\n TRACK 10 AUDIO\n", "Cool", 3);
    CHECK(s.find("FILE \"Cool (Track 1).bin\"") != std::string::npos && s.find("FILE \"Cool (Track 10).bin\"") != std::string::npos && s.find("Old") == std::string::npos, "multi: %s", s.c_str());
    // nothing missing: leave alone
    gFiles = { "A.cue", "A.bin" };
    fix("FILE \"A.bin\" BINARY\n", "A", -1);
    // missing and no matching new file: refuse (don't guess)
    gFiles = { "A.cue", "Other.bin" };
    fix("FILE \"B.bin\" BINARY\n", "A", -1);
    // partial match in multi-track: refuse
    gFiles = { "X.cue", "X (Track 1).bin" };
    fix("FILE \"Y (Track 1).bin\" BINARY\nFILE \"Y (Track 2).bin\" BINARY\n", "X", -1);
    // unquoted names, lower-case keyword, only some missing
    gFiles = { "Neu.cue", "Neu.bin", "Old.cdt" };
    s = fix("file Alt.bin BINARY\ncdtextfile Old.cdt\n", "Neu", 1);
    CHECK(s == "file Neu.bin BINARY\ncdtextfile Old.cdt\n", "unquoted: %s", s.c_str());
    // unquoted name that gets a space -> quoted
    gFiles = { "My Disc.cue", "My Disc.bin" };
    s = fix("FILE disc.bin BINARY\n", "My Disc", 1);
    CHECK(s == "FILE \"My Disc.bin\" BINARY\n", "quote added: %s", s.c_str());
    // cdt only renamed differently: CDTEXTFILE falls back to cueBase + ext
    gFiles = { "Q.cue", "Q.bin", "Q.cdt" };
    s = fix("CDTEXTFILE \"whatever.cdt\"\nFILE \"Q.bin\" BINARY\n", "Q", 1);
    CHECK(s == "CDTEXTFILE \"Q.cdt\"\nFILE \"Q.bin\" BINARY\n", "cdt fallback: %s", s.c_str());
    // names with folders are never touched
    gFiles = { "Z.cue", "Z.bin" };
    fix("FILE \"sub/old.bin\" BINARY\n", "Z", -1);
    printf("cuerepair: %d checks passed, %d failed\n", pass, fails);
    return fails != 0;
}
