#include <string.h>
#include <strings.h>
#include <ctype.h>
#include "cueRepair.h"

namespace
{
    constexpr int MAX_REFS = 100;
    constexpr int NAME_MAX_LEN = 256;

    struct Ref
    {
        size_t start, end;      // span of the name in the text (without quotes)
        bool cdText;            // CDTEXTFILE (else FILE)
        bool missing;
        char name[NAME_MAX_LEN];
        char fixedName[NAME_MAX_LEN];
    };

    bool keywordAt(const char* p, const char* e, const char* kw)
    {
        size_t n = strlen(kw);
        if ((size_t)(e - p) < n || strncasecmp(p, kw, n) != 0)
            return false;
        return p + n < e && (p[n] == ' ' || p[n] == '\t');
    }

    // stem = name without its last extension
    size_t stemLen(const char* name)
    {
        const char* dot = strrchr(name, '.');
        return dot ? (size_t)(dot - name) : strlen(name);
    }
}

int cueRepair_fix(const char* text, size_t len, const char* cueBase,
    bool (*exists)(const char* name, void* ctx), void* ctx,
    char* out, size_t outSize, int* fixed)
{
    static Ref refs[MAX_REFS];
    int count = 0;
    if (fixed)
        *fixed = 0;

    // 1. find FILE / CDTEXTFILE names
    const char* end = text + len;
    for (const char* line = text; line < end; )
    {
        const char* eol = line;
        while (eol < end && *eol != '\n' && *eol != '\r')
            eol++;
        const char* p = line;
        while (p < eol && (*p == ' ' || *p == '\t'))
            p++;
        bool isFile = keywordAt(p, eol, "FILE");
        bool isCdt = !isFile && keywordAt(p, eol, "CDTEXTFILE");
        if ((isFile || isCdt) && count < MAX_REFS)
        {
            p += isFile ? 4 : 10;
            while (p < eol && (*p == ' ' || *p == '\t'))
                p++;
            const char* ns;
            const char* ne;
            if (p < eol && *p == '"')
            {
                ns = ++p;
                while (p < eol && *p != '"')
                    p++;
                ne = p;
            }
            else
            {
                // unquoted: FILE name TYPE -> the name is everything up to the
                // last word (FILE) or the whole rest (CDTEXTFILE)
                ns = p;
                ne = eol;
                while (ne > ns && (ne[-1] == ' ' || ne[-1] == '\t'))
                    ne--;
                if (isFile)
                {
                    const char* sp = ne;
                    while (sp > ns && sp[-1] != ' ' && sp[-1] != '\t')
                        sp--;
                    if (sp > ns)
                        ne = sp;
                    while (ne > ns && (ne[-1] == ' ' || ne[-1] == '\t'))
                        ne--;
                }
            }
            size_t n = (size_t)(ne - ns);
            if (n > 0 && n < NAME_MAX_LEN)
            {
                Ref& r = refs[count++];
                r.start = (size_t)(ns - text);
                r.end = (size_t)(ne - text);
                r.cdText = isCdt;
                memcpy(r.name, ns, n);
                r.name[n] = 0;
                r.fixedName[0] = 0;
                // names with a folder in them aren't ours to touch
                r.missing = !strchr(r.name, '/') && !strchr(r.name, '\\') && !exists(r.name, ctx);
            }
        }
        line = eol;
        while (line < end && (*line == '\n' || *line == '\r'))
            line++;
    }

    int missing = 0;
    for (int i = 0; i < count; i++)
        missing += refs[i].missing;
    if (missing == 0)
        return -1;

    // 2. the old base: common prefix of the FILE stems, cut back to before a
    //    trailing " (", "(", " - ", "_" or spaces (track numbering starts there)
    size_t common = 0;
    bool first = true;
    const char* firstName = nullptr;
    for (int i = 0; i < count; i++)
    {
        if (refs[i].cdText)
            continue;
        size_t sl = stemLen(refs[i].name);
        if (first)
        {
            firstName = refs[i].name;
            common = sl;
            first = false;
            continue;
        }
        size_t k = 0;
        while (k < common && k < sl && tolower((unsigned char)firstName[k]) == tolower((unsigned char)refs[i].name[k]))
            k++;
        common = k;
    }
    if (!firstName)
        firstName = refs[0].name, common = stemLen(refs[0].name);
    bool multi = false;
    for (int i = 0, files = 0; i < count; i++)
        if (!refs[i].cdText && ++files > 1)
            multi = true;
    if (multi)
    {
        // "Game (Track 0" -> "Game"
        while (common > 0)
        {
            char c = firstName[common - 1];
            if (c == ' ' || c == '(' || c == '-' || c == '_' || c == '[' || isdigit((unsigned char)c))
                common--;
            else if (common >= 5 && strncasecmp(firstName + common - 5, "Track", 5) == 0)
                common -= 5;
            else
                break;
        }
    }
    if (common == 0)
        return -1;

    // 3. build and check a new name for every missing file
    size_t baseLen = strlen(cueBase);
    for (int i = 0; i < count; i++)
    {
        Ref& r = refs[i];
        if (!r.missing)
            continue;
        const char* rest;
        if (strncasecmp(r.name, firstName, common) == 0)
            rest = r.name + common;
        else if (r.cdText)
            rest = r.name + stemLen(r.name);    // "Other.cdt" -> ".cdt"
        else
            return -1;
        if (baseLen + strlen(rest) >= NAME_MAX_LEN)
            return -1;
        strcpy(r.fixedName, cueBase);
        strcat(r.fixedName, rest);
        if (!exists(r.fixedName, ctx))
            return -1;
    }

    // 4. write the sheet with the new names
    size_t o = 0, pos = 0;
    int changed = 0;
    for (int i = 0; i <= count; i++)
    {
        size_t until = i < count ? refs[i].start : len;
        size_t n = until - pos;
        if (o + n >= outSize)
            return -1;
        memcpy(out + o, text + pos, n);
        o += n;
        if (i == count)
            break;
        const Ref& r = refs[i];
        const char* name = r.missing ? r.fixedName : r.name;
        size_t nl = strlen(name);
        bool quoted = r.start > 0 && text[r.start - 1] == '"';
        bool needQuotes = !quoted && strchr(name, ' ');
        if (o + nl + 2 >= outSize)
            return -1;
        if (needQuotes)
            out[o++] = '"';
        memcpy(out + o, name, nl);
        o += nl;
        if (needQuotes)
            out[o++] = '"';
        pos = r.end;
        changed += r.missing;
    }
    out[o] = 0;
    if (fixed)
        *fixed = changed;
    return (int)o;
}
