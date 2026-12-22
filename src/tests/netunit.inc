/* parts of net.c alone */
static int Hex(const char *t, BYTE *o)
{
    int n = 0, v;
    for (; *t; t++) {
        if (*t == ' ') continue;
        sscanf(t, "%2x", &v);
        o[n++] = (BYTE)v;
        t++;
    }
    return n;
}

static void UnitCipher(void)
{
    BYTE key[32], in[16], out[32], want[160], b[200], nonce[12], ad[12];
    int n, i, k, bad = 0;
    /* draft-irtf-cfrg-xchacha 2.2.1 */
    Hex("000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f", key);
    Hex("000000090000004a0000000031415927", in);
    Hex("82413b4227b27bfed30e42508a877d73a0f9e4d58a74a853c12ec41326d3ecdc", want);
    HCha(key, in, out);
    Check(memcmp(out, want, 32) == 0, "HChaCha20: test vector of the XChaCha draft");
    /* RFC 8439 2.8.2 */
    Hex("808182838485868788898a8b8c8d8e8f909192939495969798999a9b9c9d9e9f", key);
    Hex("070000004041424344454647", nonce);
    Hex("50515253c0c1c2c3c4c5c6c7", ad);
    strcpy((char *)b, "Ladies and Gentlemen of the class of '99: If I could offer you only one tip for the future, sunscreen would be it.");
    n = (int)strlen((char *)b);
    Hex("d31a8d34648e60db7b86afbc53ef7ec2a4aded51296e08fea9e2b5a736ee62d63dbea45e8ca9671282fafb69da92728b1a71de0a9e060b2905d6a5b67ecd3b36"
        "92ddbd7f2d778b8c9803aee328091b58fab324e4fad675945585808b4831d7bc3ff4def08e4b7a9de576d26586cec64b6116" "1ae10b594f09e26a7e902ecbd0600691", want);
    Seal(key, nonce, ad, 12, b, n);
    Check(n == 114 && memcmp(b, want, n + 16) == 0, "ChaCha20-Poly1305: test vector of RFC 8439");
    k = Unseal(key, nonce, ad, 12, b, n);
    Check(k && memcmp(b, "Ladies and", 10) == 0, "... and back");
    for (n = 0; n <= 130; n += 13) {
        for (i = 0; i < n; i++) b[i] = (BYTE)(i * 7);
        nonce[0] = (BYTE)n;
        Seal(key, nonce, ad, 12, b, n);
        for (i = 0; i < (n + 16) * 8; i++) {
            BYTE c[200];
            memcpy(c, b, n + 16);
            c[i / 8] ^= 1 << (i & 7);
            bad += Unseal(key, nonce, ad, 12, c, n);
        }
        ad[3] ^= 1; bad += Unseal(key, nonce, ad, 12, b, n); ad[3] ^= 1;
        bad += !Unseal(key, nonce, ad, 12, b, n);
        for (i = 0; i < n; i++) bad += b[i] != (BYTE)(i * 7);
    }
    Check(!bad, "every single changed bit is noticed, all lengths");
}

static void UnitCode(void)
{
    static const wchar_t *const k_no[] = { L"", L"hallo", L"192.168.1.2", L"1234", L"ABCD-EFGH-JKMN-PQRS-TVWX-YZ23", L"WIC1-ABCDEFG", L"\x4E2D\x6587-1234-1234", NULL };
    int i, k, j, n, bad = 0, wrong = 0, tried = 0, len[2][2] = { { 0, 0 }, { 0, 0 } }, luck = 0;
    LONGLONG t0;
    BYTE key[32];
    wchar_t t[40], u[80];
    srand(1);
    for (i = 0; i < 3000; i++) {
        Code c, d;
        int usual = i & 1, kind = 1 + (i >> 1 & 1);
        memset(&c, 0, sizeof(c));
        c.kind = kind;
        c.a.ip = htonl((DWORD)(1 + rand() % 223) << 24 | (rand() & 0xFFF) << 12 | (rand() & 0xFFF));
        c.a.port = htons((WORD)(usual ? NET_PORT : 1024 + rand()));
        c.secret = ((ULONGLONG)rand() << 30 ^ (ULONGLONG)rand() << 15 ^ rand()) & (((ULONGLONG)1 << (kind == 1 ? 35 : usual ? 15 : 19)) - 1);
        CodeText(&c, t);
        n = lstrlenW(t);
        len[kind - 1][usual] = n;
        if (CodeRead(t, &d) != kind || d.a.ip != c.a.ip || d.a.port != c.a.port || d.secret != c.secret) { bad++; continue; }
        for (k = j = 0; t[k]; k++) {
            wchar_t ch = t[k];
            if (ch == L'-') { if (i % 3) continue; ch = L' '; }
            u[j++] = ch == L'0' ? L'o' : ch == L'1' ? (i & 4 ? L'l' : L'I') : ch >= L'A' && i & 8 ? ch + 32 : ch;
        }
        u[j++] = L'\r'; u[j++] = L'\n'; u[j] = 0;
        bad += CodeRead(u, &d) != kind || d.secret != c.secret;
        if (i % 10) continue;
        for (k = 0; k < n; k++) {            /* one wrong sign */
            wchar_t keep = t[k];
            if (keep == L'-') continue;
            for (j = 0; j < 32; j++) {
                t[k] = k_abc[j];
                if (t[k] != keep) tried++, wrong += CodeRead(t, &d) != 0;
            }
            t[k] = keep;
        }
        for (k = 0; k + 1 < n; k++) {
            int q = t[k + 1] == L'-' ? k + 2 : k + 1;
            wchar_t x = t[k];
            if (x == L'-' || x == t[q]) continue;
            t[k] = t[q]; t[q] = x;
            tried++, wrong += CodeRead(t, &d) != 0;
            t[q] = t[k]; t[k] = x;
            lstrcpyW(u, t); memmove(u + k, u + k + 1, (n - k) * sizeof(wchar_t));
            tried++, wrong += CodeRead(u, &d) != 0;
        }
        for (k = 0; k < 40; k++) {           /* quite different ones */
            for (j = 0; j < n; j++) u[j] = t[j] == L'-' ? L'-' : k_abc[rand() & 31];
            u[n] = 0;
            luck += CodeRead(u, &d) != 0;
        }
    }
    printf("    length with dashes: invitation %d (other port %d), answer %d (other port %d); example %ls\n", len[0][1], len[0][0], len[1][1], len[1][0], t);
    Check(!bad && len[0][1] == 19 && len[0][0] == 24 && len[1][1] == 14 && len[1][0] == 19, "codes: 3000 there and back, small letters, O for 0, blanks, line end");
    Check(tried > 100000 && !wrong, "typing errors: every wrong, swapped or missing sign is noticed");
    Check(luck < 20, "random text: about one in 4096 looks like a code");
    for (i = bad = 0; k_no[i]; i++) bad += Net_IsCode(k_no[i]) != 0;
    Check(!bad && !Net_IsCode(NULL), "no codes");
    t0 = Us(); Stretch(1234567, key); t0 = Us() - t0;
    printf("    key from the secret: %.0f ms (%02x)\n", t0 / 1000.0, key[0]);
    Check(t0 > MS(4) && t0 < MS(1000), "the key takes a moment, but not long");
    for (i = bad = 0; i < NEL(k_text); i++)
        for (k = 0; k < 2; k++)
            if (lstrlenW(k_text[i][k]) > 199) { bad++; printf("    too long (%d): %ls\n", lstrlenW(k_text[i][k]), k_text[i][k]); }
    Check(!bad, "all texts fit, both languages");
}

static void UnitStun(void)
{
    static const BYTE id[12] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 };
    /* the answer of RFC 5769 2.2 */
    BYTE r[200], id2[12], b[200];
    Addr a;
    int n = Hex("0101003c2112a442b7e7a701bc34d686fa87dfae8022000b7465737420766563746f7220002000080001a147e112a643000800142b91f599fd9e90c38c7489f92af9ba53f06be7d780280004c07d4c96", r), i, k, bad = 0;
    memcpy(id2, r + 8, 12);
    Check(n == 80 && StunRead(r, n, id2, &a) && a.ip == inet_addr("192.0.2.1") && ntohs(a.port) == 32853, "STUN: test vector of RFC 5769");
    memset(b, 0, sizeof(b));
    Hex("0101000c2112a4420102030405060708090a0b0c0001000800013039c6336407", b);
    Check(StunRead(b, 32, id, &a) && a.ip == inet_addr("198.51.100.7") && ntohs(a.port) == 12345, "STUN: old server, plain address");
    Hex("010100182112a4420102030405060708090a0b0c00010008000111110a00000100200008000111 2bea12d547", b);
    Check(StunRead(b, 44, id, &a) && a.ip == inet_addr("203.0.113.5") && ntohs(a.port) == 0x3039, "STUN: both kinds, the unchanged one counts");
    b[8] ^= 1; Check(!StunRead(b, 44, id, &a), "STUN: answer to another question"); b[8] ^= 1;
    for (i = 0; i < 44; i++) bad += StunRead(b, i, id, &a);
    Check(!bad, "STUN: cut off");
    srand(2);
    for (i = 0; i < 200000; i++) {
        BYTE *h = (BYTE *)HeapAlloc(GetProcessHeap(), 0, 44);
        memcpy(h, b, 44);
        for (k = 1 + rand() % 6; k > 0; k--) h[rand() % 44] = (BYTE)rand();
        StunRead(h, 20 + rand() % 25, id, &a);
        HeapFree(GetProcessHeap(), 0, h);
    }
    Check(1, "STUN: 200000 damaged answers");
}

static void UnitRouter(void)
{
    static const char k_xml[] = "HTTP/1.1 200 OK\r\n\r\n<root><device><serviceList><service><serviceType>urn:schemas-upnp-org:service:Layer3Forwarding:1</serviceType>"
        "<controlURL>/no</controlURL></service></serviceList><deviceList><device><service>\n <serviceType>urn:schemas-upnp-org:service:WANPPPConnection:1</serviceType>\n"
        " <serviceId>x</serviceId><controlURL> ctl/ppp </controlURL></service><service><serviceType>urn:schemas-upnp-org:service:WANIPConnection:2</serviceType>"
        "<controlURL>http://192.168.1.1:49000/igd</controlURL></service></device></deviceList></device></root>";
    static Upnp u;
    char p[200];
    WORD port;
    DWORD r = inet_addr("192.168.1.1");
    int i, k, ok;
    ok = UpUrl("http://192.168.1.1:49000/igd.xml\r\n", r, &port, p, sizeof(p)) && ntohs(port) == 49000 && !strcmp(p, "/igd.xml") &&
         UpUrl("http://192.168.1.1\r\n", r, &port, p, sizeof(p)) && ntohs(port) == 80 && !strcmp(p, "/");
    Check(ok, "router: address of the description");
    ok = !UpUrl("http://192.168.1.2/x", r, &port, p, sizeof(p)) && !UpUrl("https://192.168.1.1/x", r, &port, p, sizeof(p)) && !UpUrl("http://192.168.1.1.evil.example/x", r, &port, p, sizeof(p)) &&
         !UpUrl("http://192.168.1.1:99999/x", r, &port, p, sizeof(p)) && !UpUrl("http://192.168.1.1:0/x", r, &port, p, sizeof(p)) && !UpUrl("http://127.0.0.1/x", r, &port, p, sizeof(p)) &&
         !UpUrl("http://192.168.1.1@evil.example/x", r, &port, p, sizeof(p));
    Check(ok, "router: sends us nowhere else");
    u.router = r; u.rport = htons(49000); u.buf = (char *)malloc(4096);
    strcpy(u.buf, k_xml);
    UpServices(&u);
    Check(u.nsvc == 2 && !strcmp(u.ctl[0], "/ctl/ppp") && !strcmp(u.ctl[1], "/igd") && strstr(u.type[0], "WANPPP") && strstr(u.type[1], "WANIPConnection:2"), "router: both services found");
    srand(3);
    for (i = 0; i < 30000; i++) {
        int n = (int)strlen(k_xml);
        strcpy(u.buf, k_xml);
        for (k = 1 + rand() % 12; k > 0; k--) u.buf[rand() % n] = "<>/:\0 a\n"[rand() % 8];
        if (rand() & 1) u.buf[rand() % n] = 0;
        UpServices(&u);
        for (k = 0; k < u.nsvc; k++) if (strlen(u.ctl[k]) >= sizeof(u.ctl[0]) || strlen(u.type[k]) >= sizeof(u.type[0])) ok = 0;
    }
    free(u.buf);
    Check(ok, "router: 30000 damaged descriptions");
}

static void UnitFrames(int host)
{
    Code c;
    Net *n;
    Addr peer;
    BYTE np[16] = { 1 }, nh[16] = { 2 }, b[MAXPKT];
    int i, k, len, bad = 0;
    memset(&c, 0, sizeof(c));
    c.kind = 1; c.a.ip = peer.ip = inet_addr("192.0.2.99"); c.a.port = peer.port = htons(9); c.secret = 5;
    n = NetNew(host, 0xFFFFFF, &c);
    if (!n) { Check(0, "NetNew"); return; }
    LinkBegin(n, np, nh, &peer);
    n->sure = 1;
    srand(4 + host);
    for (i = 0; i < 60000; i++) {
        BYTE *h;
        n->now = Us();
        for (len = 0; len < 900 && rand() % 4; ) {
            int type = 1 + rand() % 6, l = rand() % 80;
            BYTE *p = b + len;
            for (k = 0; k < 120; k++) p[k] = (BYTE)rand();
            p[0] = (BYTE)type;
            if (rand() % 8) {
                p[1] = (BYTE)(rand() % (NSTREAM + 1)); p[2] = (BYTE)(n->s[p[1] % NSTREAM].gen + (rand() % 8 == 0)); p[3] = (BYTE)(rand() % 16);
                Wr32(p + 4, n->s[p[1] % NSTREAM].inBase + rand() % 3000 * (rand() % 5 ? 1 : 100) - 200); p[8] = (BYTE)l; p[9] = 0;
                if (type == F_ACK) { memcpy(p + 1, &n->txPn, 6); p[1] -= (BYTE)(rand() % 5); p[7] = (BYTE)(rand() % 10); }
                if (type == F_WINDOW) Wr32(p + 3, n->s[p[1] % NSTREAM].outMax + rand() % 5000);
            }
            len += type == F_PING || type == F_BYE ? 1 : type == F_WINDOW ? 7 : type == F_ACK ? 8 + 4 * (p[7] % 9) : type == F_STREAM ? 10 + l : 1 + l;
        }
        h = (BYTE *)HeapAlloc(GetProcessHeap(), 0, len ? len : 1);
        memcpy(h, b, len);
        if (Frames(n, h, len) && rand() % 3) Mark(n, n->rxTop + 1 + rand() % 3);
        HeapFree(GetProcessHeap(), 0, h);
        n->bye = 0;
        if (rand() % 3 == 0) Flush(n);
        for (k = 0; k < NSTREAM; k++) {
            Stream *t = &n->s[k];
            if (!t->used) continue;
            if (t->nr < 0 || t->nr > NRANGE || LEFT(t->inTop, t->inBase) < 0 || t->inTop - t->inBase > INBUF || t->outEnd - t->outBase > OUTBUF || t->segTail - t->segHead > NSEG) bad++;
            if (StreamDone(t) || rand() % 200 == 0) StreamFree(t);
        }
        if (n->fly < 0 || n->flyN < 0) bad++;
    }
    NetFree(n);
    Check(!bad, host ? "60000 packets of nonsense from a partner with a valid code" : "... and from a host");
}

static void Unit(void)
{
    UnitCipher();
    UnitCode();
    UnitStun();
    UnitRouter();
    UnitFrames(1);
    UnitFrames(0);
}
