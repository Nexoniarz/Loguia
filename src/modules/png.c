/* PNG pictures: lg_png_decode, built when LOGUIA_PNG is defined. A small inflate (after zlib's
   "puff") and the PNG filters: every colour type and bit depth, not interlaced. */
#ifdef LOGUIA_PNG

typedef struct { const unsigned char *in; size_t inlen, incnt; unsigned bitbuf; int bitcnt; unsigned char *out; size_t outlen, outcnt; int error; } lg__inf;
typedef struct { short count[16]; short symbol[288]; } lg__huff;

static int lg__inf_bits(lg__inf *s, int need) {
    long val = s->bitbuf;
    while (s->bitcnt < need) {
        if (s->incnt >= s->inlen) { s->error = 1; return 0; }
        val |= (long)s->in[s->incnt++] << s->bitcnt;
        s->bitcnt += 8;
    }
    s->bitbuf = (unsigned)(val >> need);
    s->bitcnt -= need;
    return (int)(val & ((1L << need) - 1));
}
static int lg__inf_decode(lg__inf *s, const lg__huff *h) {
    int code = 0, first = 0, index = 0, len;
    for (len = 1; len <= 15; len++) {
        int count;
        code |= lg__inf_bits(s, 1);
        if (s->error) return -1;
        count = h->count[len];
        if (code - count < first) return h->symbol[index + (code - first)];
        index += count; first += count; first <<= 1; code <<= 1;
    }
    s->error = 1;
    return -1;
}
static int lg__inf_build(lg__huff *h, const short *length, int n) {
    short offs[16];
    int symbol, len, left = 1;
    for (len = 0; len <= 15; len++) h->count[len] = 0;
    for (symbol = 0; symbol < n; symbol++) h->count[length[symbol]]++;
    if (h->count[0] == n) return 0;
    for (len = 1; len <= 15; len++) { left <<= 1; left -= h->count[len]; if (left < 0) return left; }
    offs[1] = 0;
    for (len = 1; len < 15; len++) offs[len + 1] = (short)(offs[len] + h->count[len]);
    for (symbol = 0; symbol < n; symbol++) if (length[symbol]) h->symbol[offs[length[symbol]]++] = (short)symbol;
    return left;
}
static int lg__inf_codes(lg__inf *s, const lg__huff *lc, const lg__huff *dc) {
    static const short lens[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
    static const short lext[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
    static const short dists[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
    static const short dext[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
    int symbol;
    do {
        symbol = lg__inf_decode(s, lc);
        if (symbol < 0) return 1;
        if (symbol < 256) {
            if (s->outcnt >= s->outlen) return 1;
            s->out[s->outcnt++] = (unsigned char)symbol;
        } else if (symbol > 256) {
            int len;
            unsigned dist;
            symbol -= 257;
            if (symbol >= 29) return 1;
            len = lens[symbol] + lg__inf_bits(s, lext[symbol]);
            symbol = lg__inf_decode(s, dc);
            if (symbol < 0 || symbol >= 30) return 1;
            dist = (unsigned)(dists[symbol] + lg__inf_bits(s, dext[symbol]));
            if (s->error || dist > s->outcnt || s->outcnt + (size_t)len > s->outlen) return 1;
            while (len--) { s->out[s->outcnt] = s->out[s->outcnt - dist]; s->outcnt++; }
        }
    } while (symbol != 256);
    return 0;
}
static int lg__inflate(const unsigned char *in, size_t inlen, unsigned char *out, size_t outlen) {
    lg__inf s;
    int last;
    static const short order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
    s.in = in; s.inlen = inlen; s.incnt = 0; s.bitbuf = 0; s.bitcnt = 0; s.out = out; s.outlen = outlen; s.outcnt = 0; s.error = 0;
    do {
        int type;
        last = lg__inf_bits(&s, 1);
        type = lg__inf_bits(&s, 2);
        if (s.error) return 0;
        if (type == 0) {
            unsigned len;
            s.bitbuf = 0; s.bitcnt = 0;
            if (s.incnt + 4 > s.inlen) return 0;
            len = s.in[s.incnt] | (unsigned)s.in[s.incnt + 1] << 8;
            s.incnt += 4;
            if (s.incnt + len > s.inlen || s.outcnt + len > s.outlen) return 0;
            memcpy(s.out + s.outcnt, s.in + s.incnt, len);
            s.incnt += len; s.outcnt += len;
        } else if (type == 1 || type == 2) {
            lg__huff lc, dc;
            short lengths[320];
            int i;
            if (type == 1) {
                for (i = 0; i < 144; i++) lengths[i] = 8;
                for (; i < 256; i++) lengths[i] = 9;
                for (; i < 280; i++) lengths[i] = 7;
                for (; i < 288; i++) lengths[i] = 8;
                lg__inf_build(&lc, lengths, 288);
                for (i = 0; i < 30; i++) lengths[i] = 5;
                lg__inf_build(&dc, lengths, 30);
            } else {
                int nlen = lg__inf_bits(&s, 5) + 257, ndist = lg__inf_bits(&s, 5) + 1, ncode = lg__inf_bits(&s, 4) + 4, index = 0;
                if (nlen > 286 || ndist > 30) return 0;
                for (i = 0; i < ncode; i++) lengths[order[i]] = (short)lg__inf_bits(&s, 3);
                for (; i < 19; i++) lengths[order[i]] = 0;
                if (s.error || lg__inf_build(&lc, lengths, 19) != 0) return 0;
                while (index < nlen + ndist) {
                    int symbol = lg__inf_decode(&s, &lc), len = 0, rep;
                    if (symbol < 0) return 0;
                    if (symbol < 16) lengths[index++] = (short)symbol;
                    else {
                        if (symbol == 16) { if (index == 0) return 0; len = lengths[index - 1]; rep = 3 + lg__inf_bits(&s, 2); }
                        else if (symbol == 17) rep = 3 + lg__inf_bits(&s, 3);
                        else rep = 11 + lg__inf_bits(&s, 7);
                        if (index + rep > nlen + ndist) return 0;
                        while (rep--) lengths[index++] = (short)len;
                    }
                }
                if (lengths[256] == 0) return 0;
                if (lg__inf_build(&lc, lengths, nlen) < 0 || lg__inf_build(&dc, lengths + nlen, ndist) < 0) return 0;
            }
            if (lg__inf_codes(&s, &lc, &dc)) return 0;
        } else return 0;
    } while (!last);
    return s.outcnt == outlen;
}

static unsigned lg__png_u32(const unsigned char *p) { return (unsigned)p[0] << 24 | (unsigned)p[1] << 16 | (unsigned)p[2] << 8 | p[3]; }

/* Decodes a PNG file in memory to w * h * 4 bytes of RGBA (free it with lg_png_free). NULL for anything
   else, interlaced files included. */
LGDEF unsigned char *lg_png_decode(const void *data, int size, int *w, int *h) {
    const unsigned char *p = (const unsigned char *)data, *end = p + size;
    unsigned char *idat = 0, *raw = 0, *rgba = 0, plte[768], trns[256];
    size_t idat_len = 0, row, stride, rawlen;
    unsigned width = 0, height = 0;
    int depth = 0, type = 0, interlace = 0, ncolors = 0, ntrns = 0, channels, bpp;
    unsigned y, x;
    static const unsigned char sig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
    if (size < 33 || memcmp(p, sig, 8)) return 0;
    memset(trns, 255, sizeof trns);
    for (p += 8; p + 12 <= end;) {
        unsigned len = lg__png_u32(p);
        const unsigned char *body = p + 8;
        if (len > 0x7fffffffu || body + len + 4 > end) break;
        if (!memcmp(p + 4, "IHDR", 4) && len >= 13) {
            width = lg__png_u32(body); height = lg__png_u32(body + 4);
            depth = body[8]; type = body[9]; interlace = body[12];
        } else if (!memcmp(p + 4, "PLTE", 4)) {
            ncolors = (int)(len / 3 > 256 ? 256 : len / 3);
            memcpy(plte, body, (size_t)ncolors * 3);
        } else if (!memcmp(p + 4, "tRNS", 4) && type == 3) {
            ntrns = (int)(len > 256 ? 256 : len);
            memcpy(trns, body, (size_t)ntrns);
        } else if (!memcmp(p + 4, "IDAT", 4)) {
            unsigned char *more = (unsigned char *)LOGUIA_REALLOC(idat, idat_len + len);
            if (!more) { LOGUIA_FREE(idat); return 0; }
            idat = more;
            memcpy(idat + idat_len, body, len);
            idat_len += len;
        } else if (!memcmp(p + 4, "IEND", 4)) break;
        p = body + len + 4;
    }
    (void)ntrns;
    channels = type == 0 ? 1 : type == 2 ? 3 : type == 3 ? 1 : type == 4 ? 2 : type == 6 ? 4 : 0;
    if (!idat || !width || !height || width > 16384 || height > 16384 || interlace || !channels || (depth != 1 && depth != 2 && depth != 4 && depth != 8 && depth != 16) ||
        (type == 3 && (depth > 8 || !ncolors)) || idat_len < 6) { LOGUIA_FREE(idat); return 0; }
    bpp = channels * depth >= 8 ? channels * depth / 8 : 1;
    stride = ((size_t)width * (size_t)channels * (size_t)depth + 7) / 8;
    rawlen = (stride + 1) * height;
    raw = (unsigned char *)LOGUIA_MALLOC(rawlen);
    rgba = (unsigned char *)LOGUIA_MALLOC((size_t)width * height * 4);
    if (!raw || !rgba || !lg__inflate(idat + 2, idat_len - 2, raw, rawlen)) { LOGUIA_FREE(idat); LOGUIA_FREE(raw); LOGUIA_FREE(rgba); return 0; }
    LOGUIA_FREE(idat);
    for (y = 0; y < height; y++) {          /* undo the filters in place */
        unsigned char *line = raw + (size_t)y * (stride + 1), *prev = y ? line - (stride + 1) + 1 : 0;
        int f = line[0];
        unsigned char *c = line + 1;
        for (row = 0; row < stride; row++) {
            int a = row >= (size_t)bpp ? c[row - (size_t)bpp] : 0, b = prev ? prev[row] : 0, cc = prev && row >= (size_t)bpp ? prev[row - (size_t)bpp] : 0, v = c[row];
            if (f == 1) v += a;
            else if (f == 2) v += b;
            else if (f == 3) v += (a + b) / 2;
            else if (f == 4) { int pa = b - cc, pb = a - cc, pc = pa + pb; pa = pa < 0 ? -pa : pa; pb = pb < 0 ? -pb : pb; pc = pc < 0 ? -pc : pc; v += pa <= pb && pa <= pc ? a : pb <= pc ? b : cc; }
            else if (f != 0) { LOGUIA_FREE(raw); LOGUIA_FREE(rgba); return 0; }
            c[row] = (unsigned char)v;
        }
    }
    for (y = 0; y < height; y++) {
        const unsigned char *c = raw + (size_t)y * (stride + 1) + 1;
        unsigned char *o = rgba + (size_t)y * width * 4;
        for (x = 0; x < width; x++, o += 4) {
            unsigned v[4] = { 0, 0, 0, 255 };
            int k;
            for (k = 0; k < channels; k++) {
                size_t bit = ((size_t)x * (size_t)channels + (size_t)k) * (size_t)depth;
                unsigned s;
                if (depth == 8) s = c[bit / 8];
                else if (depth == 16) s = c[bit / 8];       /* the high byte */
                else s = ((unsigned)c[bit / 8] >> (8 - depth - (int)(bit % 8))) & ((1u << depth) - 1);
                v[k] = s;
            }
            if (type == 3) { unsigned i = v[0] < (unsigned)ncolors ? v[0] : 0; o[0] = plte[i * 3]; o[1] = plte[i * 3 + 1]; o[2] = plte[i * 3 + 2]; o[3] = trns[i]; }
            else if (type == 0) { unsigned g = depth < 8 ? v[0] * 255 / ((1u << depth) - 1) : v[0]; o[0] = o[1] = o[2] = (unsigned char)g; o[3] = 255; }
            else if (type == 4) { o[0] = o[1] = o[2] = (unsigned char)v[0]; o[3] = (unsigned char)v[1]; }
            else { o[0] = (unsigned char)v[0]; o[1] = (unsigned char)v[1]; o[2] = (unsigned char)v[2]; o[3] = type == 6 ? (unsigned char)v[3] : 255; }
        }
    }
    LOGUIA_FREE(raw);
    *w = (int)width; *h = (int)height;
    return rgba;
}
LGDEF void lg_png_free(unsigned char *rgba) { LOGUIA_FREE(rgba); }

#endif /* LOGUIA_PNG */
