/*
 * switch_text.c -- "Xbox" in the game's on-screen text becomes "Nintendo
 * Switch" (NBASV2NX_SWITCH_TEXT, default 1; 0 = the disc's text).
 *
 * The UI text is locale/xloc_fe.euk / xloc_gm.euk (and .fre): EA "C0FB"
 * packs of string tables. Of all of them only two English strings name the
 * console, both in xloc_fe.euk's memcard_xbox.txt (the save / load
 * messages). xloc_gm.euk only has "xbox" in section names; the French tables
 * hold "do not translate" placeholders there; default.xbe has no "Xbox" UI
 * text (its hits are the kernel import, the PDB path, the section names
 * "memcard_xbox.txt" etc., which the code looks sections up by, and EAGL
 * renderer identifiers); save paths (E:\UDATA\45410027), section names and
 * file names are never touched.
 *
 * Layout (checked: all 204 sections of the four PAL tables rebuild
 * byte-identically with the rules below):
 *   pack     u8 C0 FB, u16 BE header length - 4, u16 BE section count, then
 *            per section: u24 BE offset, u24 BE size, NUL-terminated name.
 *            Sections follow the header (aligned to 4) back to back; every
 *            size is a multiple of 4.
 *   section  "LOCH" chunk (0x14 bytes, kept), then "LOCL": u32 size (from
 *            "LOCL" to the end), u32 0, u32 count, count x u32 offset (from
 *            "LOCL"), then the UTF-16LE strings in order, each followed by
 *            two 0 chars (an empty string by one), the chunk padded to 4.
 * A replaced string changes its section's offsets and size and moves the
 * later sections; the header's names keep their length, so it is unchanged.
 * Nothing can overflow into a neighbour: the whole pack is rebuilt, then
 * parsed again and compared string by string with the disc's (every string
 * equal except the replaced ones) before it is written.
 *
 * The disc is never written: the copy goes to <system dir>/override/
 * xloc_fe.euk (only when it changes, through .tmp + rename) and the game's
 * open of locale/xloc_fe.euk is redirected to it (main.c). A replacement
 * whose original text is not exactly the PAL disc's is skipped.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

typedef struct {
    const char *section;
    unsigned index;
    const char *from;       /* the disc's text, exactly (\n is the game's two characters) */
    const char *to;
} TextFix;

/* The save box keeps one line (43 characters, the original was 40); the
 * no-space message is re-wrapped so no line is longer than the longest
 * already in it (38). */
static const TextFix k_fixes[] = {
    { "memcard_xbox.txt", 0,
      "Please don't turn off your Xbox console.",
      "Please don't turn off your Nintendo Switch." },
    { "memcard_xbox.txt", 25,
      "Your Xbox doesn't have enough\\nfree blocks to save the game.\\nYou need to free %1d more blocks."
      "\\n\\n Choose Yes to continue without saving\\n or No to free more blocks.",
      "Your Nintendo Switch doesn't have\\nenough free blocks to save the game.\\nYou need to free %1d more blocks."
      "\\n\\n Choose Yes to continue without saving\\n or No to free more blocks." },
};
#define NFIX ((int)(sizeof k_fixes / sizeof k_fixes[0]))

static uint32_t be24(const uint8_t *p) { return (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2]; }
static uint32_t le32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void put_be24(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 16); p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)v; }
static void put_le32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

typedef struct {
    const char *name;
    uint32_t dir_at;        /* where its offset / size sit in the header */
    uint32_t off, size;
} Sect;

#define MAXSECT 256

/* Parse the pack's directory. Returns the section count, or -1. */
static int pack_dir(const uint8_t *b, size_t len, Sect *s, uint32_t *hdr_end)
{
    uint32_t p = 6, i, n;
    if (len < 6 || b[0] != 0xC0 || b[1] != 0xFB)
        return -1;
    n = (uint32_t)b[4] << 8 | b[5];
    if (n == 0 || n > MAXSECT)
        return -1;
    for (i = 0; i < n; i++) {
        const uint8_t *z;
        if (p + 7 > len) return -1;
        s[i].dir_at = p;
        s[i].off = be24(b + p);
        s[i].size = be24(b + p + 3);
        s[i].name = (const char *)b + p + 6;
        z = memchr(b + p + 6, 0, len - (p + 6));
        if (!z) return -1;
        p = (uint32_t)(z - b) + 1;
        if (s[i].off > len || s[i].size > len - s[i].off) return -1;
    }
    if (((uint32_t)b[2] << 8 | b[3]) + 4 != p)      /* the header-length field */
        return -1;
    *hdr_end = p;
    return (int)n;
}

/* A section's string table: count, and string k (UTF-16LE, *n chars). */
static int sect_strings(const uint8_t *c, uint32_t size, uint32_t *count)
{
    uint32_t lsize, cnt;
    if (size < 0x14 + 16 || memcmp(c, "LOCH", 4) || memcmp(c + 0x14, "LOCL", 4))
        return 0;
    lsize = le32(c + 0x18);
    cnt = le32(c + 0x20);
    if (lsize > size - 0x14 || 16 + 4ull * cnt > lsize)
        return 0;
    *count = cnt;
    return 1;
}

static const uint8_t *sect_string(const uint8_t *c, uint32_t size, uint32_t k, uint32_t *nchars)
{
    uint32_t lsize = le32(c + 0x18), o = le32(c + 0x24 + 4 * k), q;
    const uint8_t *l = c + 0x14;
    (void)size;
    if (o >= lsize) return NULL;
    for (q = o; q + 1 < lsize; q += 2)
        if (!l[q] && !l[q + 1]) {
            *nchars = (q - o) / 2;
            return l + o;
        }
    return NULL;
}

static int str_is(const uint8_t *u, uint32_t n, const char *a)
{
    uint32_t i;
    if (strlen(a) != n) return 0;
    for (i = 0; i < n; i++)
        if (u[2 * i] != (uint8_t)a[i] || u[2 * i + 1]) return 0;
    return 1;
}

/* Rebuild section c with string k replaced by ascii text `to`. Returns the
 * new section's size (written to out, which has room), 0 on failure. */
static uint32_t sect_rebuild(const uint8_t *c, uint32_t size, const int *repl_idx, const char *const *repl_to,
                             int nrepl, uint8_t *out)
{
    uint32_t cnt, k, w, head;
    int r;
    if (!sect_strings(c, size, &cnt))
        return 0;
    memcpy(out, c, 0x14);                           /* LOCH */
    memcpy(out + 0x14, "LOCL", 4);
    head = 16 + 4 * cnt;
    w = head;                                       /* write position from LOCL */
    for (k = 0; k < cnt; k++) {
        uint32_t n, i;
        const uint8_t *s = NULL;
        const char *to = NULL;
        for (r = 0; r < nrepl; r++)
            if ((uint32_t)repl_idx[r] == k) to = repl_to[r];
        put_le32(out + 0x14 + 16 + 4 * k, w);
        if (to) {
            n = (uint32_t)strlen(to);
            for (i = 0; i < n; i++) { out[0x14 + w + 2 * i] = (uint8_t)to[i]; out[0x14 + w + 2 * i + 1] = 0; }
        } else {
            if (!(s = sect_string(c, size, k, &n))) return 0;
            memcpy(out + 0x14 + w, s, 2 * n);
        }
        w += 2 * n;
        memset(out + 0x14 + w, 0, n ? 4 : 2);       /* two 0 chars, one for "" */
        w += n ? 4 : 2;
    }
    while (w % 4) out[0x14 + w++] = 0;
    put_le32(out + 0x18, w);
    put_le32(out + 0x1C, le32(c + 0x1C));
    put_le32(out + 0x20, cnt);
    return 0x14 + w;
}

/* Patch a pack image. On success *out is malloc'd (caller frees), the count
 * of strings replaced is returned (0 = nothing to do: *out NULL), -1 on a
 * pack this does not understand or a failed self-check. */
int nbasv2_switch_text_patch(const uint8_t *b, size_t len, uint8_t **out, size_t *outlen)
{
    static Sect s[MAXSECT], t[MAXSECT];
    uint32_t hdr_end, hdr2, i, cnt;
    int n, n2, f, done = 0;
    uint8_t *o;
    size_t cap, w;

    *out = NULL; *outlen = 0;
    if ((n = pack_dir(b, len, s, &hdr_end)) < 0)
        return -1;
    /* Which fixes apply (exact original text only). */
    {
        int apply[NFIX];
        int any = 0;
        for (f = 0; f < NFIX; f++) {
            apply[f] = 0;
            for (i = 0; i < (uint32_t)n; i++) {
                uint32_t nc;
                const uint8_t *u;
                if (strcmp(s[i].name, k_fixes[f].section)) continue;
                if (!sect_strings(b + s[i].off, s[i].size, &cnt) || k_fixes[f].index >= cnt) break;
                u = sect_string(b + s[i].off, s[i].size, k_fixes[f].index, &nc);
                if (u && str_is(u, nc, k_fixes[f].from)) { apply[f] = 1; any = 1; }
                else if (u && str_is(u, nc, k_fixes[f].to)) { /* already patched */ }
                else fprintf(stderr, "[SWTEXT] %s[%u] is not the PAL disc's text: left as it is\n",
                             k_fixes[f].section, k_fixes[f].index);
                break;
            }
        }
        if (!any)
            return 0;

        cap = len + 4096;
        for (f = 0; f < NFIX; f++) cap += 2 * strlen(k_fixes[f].to) + 8;
        if (!(o = (uint8_t *)malloc(cap)))
            return -1;
        memcpy(o, b, hdr_end);                      /* header: names and lengths unchanged */
        w = hdr_end;
        while (w % 4) o[w++] = 0;
        if (w != s[0].off) { free(o); return -1; }  /* not the layout checked above */
        for (i = 0; i < (uint32_t)n; i++) {
            int idx[NFIX]; const char *to[NFIX]; int nr = 0;
            uint32_t sz;
            if (i && s[i].off != s[i - 1].off + s[i - 1].size) { free(o); return -1; }
            for (f = 0; f < NFIX; f++)
                if (apply[f] && !strcmp(s[i].name, k_fixes[f].section)) {
                    idx[nr] = (int)k_fixes[f].index; to[nr] = k_fixes[f].to; nr++;
                }
            if (nr) {
                if (!(sz = sect_rebuild(b + s[i].off, s[i].size, idx, to, nr, o + w))) { free(o); return -1; }
                done += nr;
            } else {
                memcpy(o + w, b + s[i].off, s[i].size);
                sz = s[i].size;
            }
            if (w + sz > 0xFFFFFFu || sz > 0xFFFFFFu) { free(o); return -1; }
            put_be24(o + s[i].dir_at, (uint32_t)w);
            put_be24(o + s[i].dir_at + 3, sz);
            w += sz;
        }

        /* Self-check: parse the result and compare every string with the
         * disc's; only the replaced ones may differ, and must read as asked. */
        if ((n2 = pack_dir(o, w, t, &hdr2)) != n || hdr2 != hdr_end) { free(o); return -1; }
        for (i = 0; i < (uint32_t)n; i++) {
            uint32_t c1, c2, k;
            if (strcmp(s[i].name, t[i].name)
                || !sect_strings(b + s[i].off, s[i].size, &c1) || !sect_strings(o + t[i].off, t[i].size, &c2)
                || c1 != c2 || (t[i].size % 4) || memcmp(b + s[i].off, o + t[i].off, 0x14)) {
                free(o); return -1;
            }
            for (k = 0; k < c1; k++) {
                uint32_t na, nb;
                const uint8_t *ua = sect_string(b + s[i].off, s[i].size, k, &na);
                const uint8_t *ub = sect_string(o + t[i].off, t[i].size, k, &nb);
                const char *want = NULL;
                for (f = 0; f < NFIX; f++)
                    if (apply[f] && !strcmp(s[i].name, k_fixes[f].section) && k_fixes[f].index == k)
                        want = k_fixes[f].to;
                if (!ua || !ub) { free(o); return -1; }
                if (want ? !str_is(ub, nb, want) : (na != nb || memcmp(ua, ub, 2 * na))) {
                    free(o); return -1;
                }
            }
        }
    }
    *out = o;
    *outlen = w;
    return done;
}

#ifdef SWITCH_TEXT_TEST
/* PC check against the rip: switch_text_test <xloc_fe.euk> [out] */
int main(int argc, char **argv)
{
    FILE *f;
    long len;
    uint8_t *b, *o;
    size_t olen;
    int r;
    if (argc < 2 || !(f = fopen(argv[1], "rb"))) { fprintf(stderr, "usage: %s xloc_fe.euk [out]\n", argv[0]); return 2; }
    fseek(f, 0, SEEK_END); len = ftell(f); fseek(f, 0, SEEK_SET);
    b = (uint8_t *)malloc((size_t)len);
    if (fread(b, 1, (size_t)len, f) != (size_t)len) return 2;
    fclose(f);
    r = nbasv2_switch_text_patch(b, (size_t)len, &o, &olen);
    printf("replaced %d string(s): %ld -> %zu bytes\n", r, len, olen);
    if (r > 0 && argc > 2 && (f = fopen(argv[2], "wb"))) { fwrite(o, 1, olen, f); fclose(f); }
    return r > 0 ? 0 : 1;
}
#else
/* Write <dir>/override/xloc_fe.euk, patched; its path in out (empty when the
 * disc's text stays). */
void nbasv2_SwitchTextInit(const char *game_dir, const char *dir, char *out, size_t n)
{
    extern int nbasv2_write_if_changed(const char *path, const void *buf, size_t len);
    const char *e = getenv("NBASV2NX_SWITCH_TEXT");
    char src[640];
    FILE *f;
    long len;
    uint8_t *b, *o = NULL;
    size_t olen = 0;
    int r;
    out[0] = 0;
    if (e && e[0] == '0') {
        fprintf(stderr, "[SWTEXT] off: the disc's text\n");
        return;
    }
    snprintf(src, sizeof src, "%s/locale/xloc_fe.euk", game_dir);
    if (!(f = fopen(src, "rb"))) { fprintf(stderr, "[SWTEXT] %s not found: the disc's text\n", src); return; }
    fseek(f, 0, SEEK_END); len = ftell(f); fseek(f, 0, SEEK_SET);
    b = len > 0 && len < (4 << 20) ? (uint8_t *)malloc((size_t)len) : NULL;
    if (!b || fread(b, 1, (size_t)len, f) != (size_t)len) {
        fclose(f); free(b);
        fprintf(stderr, "[SWTEXT] cannot read %s: the disc's text\n", src);
        return;
    }
    fclose(f);
    r = nbasv2_switch_text_patch(b, (size_t)len, &o, &olen);
    free(b);
    if (r <= 0) {
        fprintf(stderr, "[SWTEXT] %s: %s: the disc's text\n", src,
                r < 0 ? "not the layout this patches (or the check failed)" : "nothing to replace");
        return;
    }
    snprintf(out, n, "%s/override/xloc_fe.euk", dir);
    if (!nbasv2_write_if_changed(out, o, olen)) {
        fprintf(stderr, "[SWTEXT] cannot write %s: the disc's text\n", out);
        out[0] = 0;
    } else
        fprintf(stderr, "[SWTEXT] \"Xbox\" -> \"Nintendo Switch\" in %d string(s): %s\n", r, out);
    free(o);
}
#endif
