/* runs source in the game's Python 2.4 */
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "wicfix.h"
#include "pyrun.h"

/* interpreter globals */
#define PY_INITIALIZED   0x00E0E9EC
#define PY_TSTATE        0x00E100A4   /* PyThreadState * */
#define PY_SERVER        0x00E30D84   /* WICG_Python * */
#define PYT_STR          0x00DBE3B8   /* PyString_Type */
#define PYT_INT          0x00DC19A0   /* PyInt_Type */
#define PY_FILE_INPUT    0x101
#define PY_EVAL_INPUT    0x102
/* Counters of the loading threads (InterlockedIncrement at entry, Decrement at exit) */
static const DWORD k_loading[4] = { 0x00EA9E30, 0x00EA9E34, 0x00EA9E38, 0x00EA9E3C };

/* interpreter functions (all cdecl) */
typedef struct PyObj { int rc; struct PyObj *type; } PyObj;
typedef void (__cdecl *DeallocFn)(PyObj *);
#define PY_TP_DEALLOC 0x18            /* type object: tp_dealloc */

#define pPyRun_StringFlags   ((PyObj *(__cdecl *)(const char *, int, PyObj *, PyObj *, void *))0x004946C0)
#define pPyImport_AddModule  ((PyObj *(__cdecl *)(const char *))0x004A4120)
#define pPyModule_GetDict    ((PyObj *(__cdecl *)(PyObj *))0x004D0400)
#define pPyDict_GetItemStr   ((PyObj *(__cdecl *)(PyObj *, const char *))0x004D26E0)
#define pPyErr_Fetch         ((void (__cdecl *)(PyObj **, PyObj **, PyObj **))0x004A71C0)
#define pPyErr_Restore       ((void (__cdecl *)(PyObj *, PyObj *, PyObj *))0x004A6F20)
#define pPyErr_Clear         ((void (__cdecl *)(void))0x004A71F0)

static const struct { DWORD va; BYTE b[16]; const char *name; } k_fn[] = {
    { 0x004946C0, { 0x83,0xEC,0x1C,0x56,0x8B,0x74,0x24,0x34,0x85,0xF6,0x57,0x74,0x0F,0xF7,0x06,0x00 }, "PyRun_StringFlags" },
    { 0x004A4120, { 0xA1,0xA4,0x00,0xE1,0x00,0x53,0x56,0x8B,0x70,0x04,0x83,0x7E,0x08,0x00,0x57,0x75 }, "PyImport_AddModule" },
    { 0x004D0400, { 0x56,0x8B,0x74,0x24,0x08,0x8B,0x46,0x04,0x3D,0xB8,0x41,0xDC,0x00,0x74,0x25,0x68 }, "PyModule_GetDict" },
    { 0x004D26E0, { 0x8B,0x44,0x24,0x08,0x56,0x50,0xE8,0x35,0xCE,0xFC,0xFF,0x8B,0xF0,0x83,0xC4,0x04 }, "PyDict_GetItemString" },
    { 0x004A71C0, { 0xA1,0xA4,0x00,0xE1,0x00,0x8B,0x48,0x28,0x8B,0x54,0x24,0x04,0x89,0x0A,0x8B,0x48 }, "PyErr_Fetch" },
    { 0x004A6F20, { 0x8B,0x44,0x24,0x0C,0x85,0xC0,0x53,0x56,0x8B,0x35,0xA4,0x00,0xE1,0x00,0x57,0x74 }, "PyErr_Restore" },
    { 0x004A71F0, { 0xA1,0xA4,0x00,0xE1,0x00,0x8B,0x48,0x28,0x85,0xC9,0x56,0x8B,0x70,0x2C,0x57,0x8B }, "PyErr_Clear" },
    { 0x00493720, { 0xA1,0xEC,0xE9,0xE0,0x00,0xC3,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC }, "Py_IsInitialized" },
    { 0x00494DA0, { 0x8B,0x44,0x24,0x04,0x6A,0x00,0x50,0xE8,0xC4,0xFC,0xFF,0xFF,0x83,0xC4,0x08,0xC3 }, "PyRun_SimpleString" },
};

static int s_ok;
static DWORD s_mainThread;
static DWORD s_fault[3];
static int s_busy;

/* The host module */
static const char k_host[] =
    "import sys\n"
    "import _codecs\n"
    "import __main__\n"
    "main = __main__.__dict__\n"
    "err = ''\n"
    "def text(v):\n"
    "    if isinstance(v, unicode):\n"
    "        return _codecs.utf_8_encode(v)[0]\n"
    "    return str(v)\n"
    "def fail():\n"
    "    global err\n"
    "    err = 'error without text'\n"
    "    try:\n"
    "        t, v, tb = sys.exc_info()\n"
    "        try:\n"
    "            s = str(getattr(t, '__name__', t))\n"
    "            err = s\n"
    "            try:\n"
    "                if v is not None:\n"
    "                    s = s + ': ' + text(v)\n"
    "            except:\n"
    "                pass\n"
    "            w = []\n"
    "            while tb is not None:\n"
    "                c = tb.tb_frame.f_code\n"
    "                if c.co_filename != '<wf_host>':\n"
    "                    w.append('%s:%d %s' % (c.co_filename, tb.tb_lineno, c.co_name))\n"
    "                tb = tb.tb_next\n"
    "            if w:\n"
    "                w.reverse()\n"
    "                s = s + ' [' + ' < '.join(w[:8]) + ']'\n"
    "            err = s\n"
    "        finally:\n"
    "            t = v = tb = c = None\n"
    "    except:\n"
    "        pass\n"
    "    sys.exc_clear()\n"
    "def comp(name, src):\n"
    "    return compile(src.replace('\\r\\n', '\\n').replace('\\r', '\\n') + '\\n', name, 'exec')\n"
    "def run(name, src):\n"
    "    global err\n"
    "    err = ''\n"
    "    try:\n"
    "        exec comp(name, src) in main\n"
    "        return 1\n"
    "    except:\n"
    "        fail()\n"
    "    return 0\n"
    "def ev(src):\n"
    "    global err\n"
    "    err = ''\n"
    "    try:\n"
    "        return text(eval(src, main))\n"
    "    except:\n"
    "        fail()\n"
    "    return None\n"
    "def mod(name, src):\n"
    "    global err\n"
    "    err = ''\n"
    "    old = sys.modules.get(name)\n"
    "    try:\n"
    "        m = type(sys)(name)\n"
    "        m.__dict__['__file__'] = name + '.py'\n"
    "        c = comp(name + '.py', src)\n"
    "        sys.modules[name] = m\n"
    "        exec c in m.__dict__\n"
    "        return 1\n"
    "    except:\n"
    "        fail()\n"
    "    if old is not None:\n"
    "        sys.modules[name] = old\n"
    "    elif name in sys.modules:\n"
    "        del sys.modules[name]\n"
    "    return 0\n";

/* text */
static DWORD Utf8Next(const BYTE **pp)
{
    const BYTE *p = *pp;
    DWORD c = *p++;
    int n = 0;
    DWORD lo = 0;
    if (c < 0x80) { *pp = p; return c; }
    if (c >= 0xC2 && c <= 0xDF) { n = 1; c &= 0x1F; lo = 0x80; }
    else if ((c & 0xF0) == 0xE0) { n = 2; c &= 0x0F; lo = 0x800; }
    else if (c >= 0xF0 && c <= 0xF4) { n = 3; c &= 0x07; lo = 0x10000; }
    else { *pp = p; return 0xFFFD; }
    while (n--) {
        if ((*p & 0xC0) != 0x80) { *pp = *pp + 1; return 0xFFFD; }
        c = (c << 6) | (*p++ & 0x3F);
    }
    if (c < lo || c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF)) { *pp = *pp + 1; return 0xFFFD; }
    *pp = p;
    return c;
}

int Py_Quote(const char *utf8, int unicode, char *out, int cap)
{
    const BYTE *p = (const BYTE *)(utf8 ? utf8 : "");
    char t[12];
    int n = 0, k;
    DWORD c;
    if (!out || cap <= 0)
        return 0;
    if (cap < 4) { out[0] = 0; return 0; }
    if (unicode)
        out[n++] = 'u';
    out[n++] = '\'';
    while (*p) {
        c = unicode ? Utf8Next(&p) : *p++;
        if (c == '\\' || c == '\'')
            k = sprintf(t, "\\%c", (int)c);
        else if (c == '\n')
            k = sprintf(t, "\\n");
        else if (c >= 0x20 && c < 0x7F) {
            t[0] = (char)c;
            k = 1;
        } else if (c < 0x100)
            k = sprintf(t, "\\x%02x", (unsigned)c);
        else if (c < 0x10000)
            k = sprintf(t, "\\u%04x", (unsigned)c);
        else
            k = sprintf(t, "\\U%08x", (unsigned)c);
        if (n + k + 2 > cap) { out[0] = 0; return 0; }
        memcpy(out + n, t, k);
        n += k;
    }
    out[n++] = '\'';
    out[n] = 0;
    return n;
}

static void CopyStr(char *out, int cap, const char *s)
{
    if (out && cap > 0) {
        strncpy(out, s, cap - 1);
        out[cap - 1] = 0;
    }
}

/* fn('<a>') or fn('<a>','<b>') in a heap block; NULL = no memory */
static char *CallText(const char *fn, const char *a, const char *b)
{
    size_t cap = strlen(fn) + 4 * strlen(a) + (b ? 4 * strlen(b) : 0) + 32;
    char *s;
    int n;
    if (cap > 0x4000000)
        return NULL;
    s = (char *)malloc(cap);
    if (!s)
        return NULL;
    n = sprintf(s, "%s(", fn);
    n += Py_Quote(a, 0, s + n, (int)cap - n);
    if (b) {
        s[n++] = ',';
        n += Py_Quote(b, 0, s + n, (int)cap - n);
    }
    strcpy(s + n, ")");
    return s;
}

/* A script that fails every frame must not fill the log */
static void LogErr(const char *what, const char *err)
{
    static DWORD s_hash;
    static int s_count;
    DWORD h = 5381;
    const char *p;
    for (p = what; *p; p++) h = h * 33 + (BYTE)*p;
    for (p = err; *p; p++) h = h * 33 + (BYTE)*p;
    if (h != s_hash) {
        s_hash = h;
        s_count = 0;
    }
    s_count++;
    if (s_count <= 3 || s_count % 1000 == 0)
        Log("Python: %.60s failed%s: %.700s", what, s_count == 3 ? " (more of these are hidden)" : "", err);
}

/* errors in the mission's own scripts */
/* 0x971F40: the game's own handler, called for every script function that failed */
static void StrObj(DWORD o, char *out, int cap)
{
    if (o && *(DWORD *)(o + 4) == PYT_STR)
        CopyStr(out, cap, (const char *)o + 0x14);
}

static DWORD DictStr(DWORD d, const char *key)
{
    DWORD mask = *(DWORD *)(d + 0x10), t = *(DWORD *)(d + 0x14), i;
    for (i = 0; i <= mask && mask < 0x10000; i++) {
        DWORD k = *(DWORD *)(t + i * 12 + 4), v = *(DWORD *)(t + i * 12 + 8);
        if (k && v && *(DWORD *)(k + 4) == PYT_STR && strcmp((const char *)k + 0x14, key) == 0)
            return v;
    }
    return 0;
}

static void __cdecl ScriptErr(void)
{
    static DWORD s_seen[40];
    static int s_n;
    __try {
        DWORD ts = *(DWORD *)PY_TSTATE, t = *(DWORD *)(ts + 0x28), v = *(DWORD *)(ts + 0x2C), tb = *(DWORD *)(ts + 0x30), h = 5381, at[64];
        char name[60] = "?", text[200] = "", w[420] = "", file[90], fn[60];
        const char *p;
        int i, k, n = 0;
        if (!t || !tb)                       /* no way there */
            return;
        StrObj(t, name, sizeof(name));
        if (*(DWORD *)(t + 4) != PYT_STR)
            StrObj(*(DWORD *)(t + 0x10), name, sizeof(name));
        if (v && *(DWORD *)(v + 4) == PYT_STR)
            StrObj(v, text, sizeof(text));
        else if (v && *(DWORD *)(t + 4) != PYT_STR && *(DWORD *)(v + 8) == t) {
            DWORD a = DictStr(*(DWORD *)(v + 0xC), "args");
            if (a && *(int *)(a + 8) > 0)
                StrObj(*(DWORD *)(a + 0xC), text, sizeof(text));
        }
        for (; tb && n < 2000; tb = *(DWORD *)(tb + 8))
            at[n++ % 64] = tb;
        for (i = n - 1, k = 0; i >= 0 && i > n - 7; i--) {
            DWORD f = at[i % 64], c = *(DWORD *)(*(DWORD *)(f + 0xC) + 0x10);
            strcpy(file, "?");
            strcpy(fn, "?");
            StrObj(*(DWORD *)(c + 0x30), file, sizeof(file));
            StrObj(*(DWORD *)(c + 0x34), fn, sizeof(fn));
            for (p = file + strlen(file); p > file && p[-1] != '\\' && p[-1] != '/'; p--)
                ;
            k += _snprintf(w + k, sizeof(w) - 1 - k, "%s%s:%d %s", k ? " < " : "", p, *(int *)(f + 0x14), fn);
            if (k < 0 || k > (int)sizeof(w) - 60)
                break;
        }
        for (p = w; *p; p++)
            h = h * 33 + (BYTE)*p;
        for (i = 0; i < s_n; i++)
            if (s_seen[i] == h)
                return;
        if (s_n >= 40)
            return;
        s_seen[s_n++] = h;
        Log("Mission script: error %s: %s [%s]%s", name, text, w, s_n == 40 ? " (more of these are hidden)" : "");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

static DWORD r_errTell = 0x00971F46;
static __declspec(naked) void Stub_ErrTell(void)
{
    __asm {
        pushad
        call ScriptErr
        popad
        push ebp
        mov ebp, esp
        and esp, 0xFFFFFFF8
        jmp dword ptr [r_errTell]
    }
}
static void ScriptErrInstall(void)
{
    static const BYTE e[] = { 0x55,0x8B,0xEC,0x83,0xE4,0xF8,0xB8,0x34,0x37,0x00,0x00 };
    PatchJmp(0x00971F40, (void *)Stub_ErrTell, e, sizeof(e), "Python: errors of mission scripts go to the log");
}

/* interpreter */
int Py_Install(void)
{
    int i, bad = 0;
    s_mainThread = GetCurrentThreadId();
    for (i = 0; i < (int)(sizeof(k_fn) / sizeof(k_fn[0])); i++)
        if (memcmp((const void *)k_fn[i].va, k_fn[i].b, sizeof(k_fn[i].b)) != 0) {
            Log("  [skipped] Python: bytes of %s at %08lX do not match", k_fn[i].name, k_fn[i].va);
            bad = 1;
        }
    s_ok = !bad;
    if (s_ok)
        Log("  [ok] Python: interpreter functions found");
    if (s_ok)
        ScriptErrInstall();
    return s_ok;
}

static void Signature(DWORD *sig)
{
    sig[0] = *(volatile DWORD *)PY_TSTATE;
    sig[1] = sig[0] ? *(volatile DWORD *)(sig[0] + 4) : 0;
    sig[2] = *(volatile DWORD *)PY_SERVER;
}

/* anyThread: called from inside the loading thread, see Py_ModuleLoading */
static int Usable(int anyThread)
{
    DWORD sig[3];
    int i;
    if (!s_ok || s_busy)
        return 0;
    if (*(volatile int *)PY_INITIALIZED == 0 || (s_fault[2] && *(volatile DWORD *)PY_SERVER == 0))
        memset(s_fault, 0, sizeof(s_fault));
    if (*(volatile int *)PY_INITIALIZED == 0 || *(volatile DWORD *)PY_TSTATE == 0)
        return 0;
    if (!anyThread) {
        if (GetCurrentThreadId() != s_mainThread || *(volatile DWORD *)PY_SERVER == 0)
            return 0;
        for (i = 0; i < 4; i++)
            if (*(volatile LONG *)k_loading[i] > 0)
                return 0;
    }
    __try {
        Signature(sig);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    return memcmp(sig, s_fault, sizeof(sig)) != 0;
}

int Py_Ready(void)
{
    return Usable(0);
}

static void DecRef(PyObj *o)
{
    if (o && --o->rc == 0)
        (*(DeallocFn *)((BYTE *)o->type + PY_TP_DEALLOC))(o);
}

static PyObj *HostDict(void)
{
    static const char k_head[] = "exec ";
    static const char k_tail[] = " in __import__('sys').modules['_wf_host'].__dict__\n";
    PyObj *host, *hostDict, *mainDict, *r;
    char *src;
    int cap, n;
    host = pPyImport_AddModule("_wf_host");
    hostDict = host ? pPyModule_GetDict(host) : NULL;
    if (!hostDict)
        return NULL;
    if (pPyDict_GetItemStr(hostDict, "mod"))
        return hostDict;
    mainDict = pPyImport_AddModule("__main__");
    mainDict = mainDict ? pPyModule_GetDict(mainDict) : NULL;
    cap = (int)sizeof(k_host) * 2 + 128;
    src = (char *)malloc(cap);
    if (!mainDict || !src) {
        free(src);
        return NULL;
    }
    n = sprintf(src, "%scompile(", k_head);
    n += Py_Quote(k_host, 0, src + n, cap - n);
    sprintf(src + n, ", '<wf_host>', 'exec')%s", k_tail);
    r = pPyRun_StringFlags(src, PY_FILE_INPUT, mainDict, mainDict, NULL);
    free(src);
    if (!r || !pPyDict_GetItemStr(hostDict, "mod")) {
        DecRef(r);
        pPyErr_Clear();
        return NULL;
    }
    DecRef(r);
    return hostDict;
}

/* Runs one host call */
static int Call(const char *call, char *out, int outCap, char *err, int errCap, const char *what, int anyThread)
{
    PyObj *d, *r, *t = NULL, *v = NULL, *tb = NULL, *e;
    int ok = 0;
    char msg[800];
    CopyStr(out, outCap, "");
    CopyStr(err, errCap, "");
    if (!Usable(anyThread)) {
        CopyStr(err, errCap, "no script interpreter now");
        return 0;
    }
    if (!call) {
        CopyStr(err, errCap, "out of memory");
        return 0;
    }
    strcpy(msg, "host script could not be made");
    s_busy = 1;
    __try {
        pPyErr_Fetch(&t, &v, &tb);
        d = HostDict();
        if (d) {
            r = pPyRun_StringFlags(call, PY_EVAL_INPUT, d, d, NULL);
            if (r && (DWORD)r->type == PYT_STR) {
                ok = 1;
                CopyStr(out, outCap, (const char *)r + 0x14);
            } else if (r && (DWORD)r->type == PYT_INT)
                ok = ((const int *)r)[2] == 1;
            if (!ok) {
                e = r ? pPyDict_GetItemStr(d, "err") : NULL;
                if (e && (DWORD)e->type == PYT_STR)
                    CopyStr(msg, sizeof(msg), (const char *)e + 0x14);
                else
                    strcpy(msg, "the host call itself failed");
            }
            DecRef(r);
        }
        pPyErr_Clear();
        if (t)
            pPyErr_Restore(t, v, tb);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = 0;
        sprintf(msg, "exception %08lX in the interpreter; scripts stay off until the next mission", GetExceptionCode());
        __try { Signature(s_fault); } __except (EXCEPTION_EXECUTE_HANDLER) { }
    }
    s_busy = 0;
    if (!ok) {
        CopyStr(err, errCap, msg);
        LogErr(what, msg);
    }
    return ok;
}

int Py_Exec(const char *src, const char *what, char *err, int cap)
{
    char name[80];
    char *c;
    int ok;
    if (!src)
        return 0;
    if (!what || !*what)
        what = "script";
    _snprintf(name, sizeof(name) - 1, "%s", what);
    name[sizeof(name) - 1] = 0;
    c = CallText("run", name, src);
    ok = Call(c, NULL, 0, err, cap, name, 0);
    free(c);
    return ok;
}

int Py_EvalStr(const char *expr, char *out, int cap)
{
    char *c;
    int ok;
    if (!expr)
        return 0;
    c = CallText("ev", expr, NULL);
    ok = Call(c, out, cap, NULL, 0, expr, 0);
    free(c);
    return ok;
}

int Py_EvalInt(const char *expr, int def)
{
    char s[32], *end;
    long v;
    if (!Py_EvalStr(expr, s, sizeof(s)))
        return def;
    if (!strcmp(s, "True"))
        return 1;
    if (!strcmp(s, "False"))
        return 0;
    v = strtol(s, &end, 10);
    if (end == s || (*end && *end != '.' && *end != 'L'))   /* "12", "12.0", "12L" */
        return def;
    return (int)v;
}

static int MakeModule(const char *name, const char *src, char *err, int cap, int anyThread)
{
    char what[80];
    char *c;
    int ok;
    if (!name || !*name || !src)
        return 0;
    _snprintf(what, sizeof(what) - 1, "module %s", name);
    what[sizeof(what) - 1] = 0;
    c = CallText("mod", name, src);
    ok = Call(c, NULL, 0, err, cap, what, anyThread);
    free(c);
    return ok;
}

int Py_Module(const char *name, const char *src, char *err, int cap)
{
    return MakeModule(name, src, err, cap, 0);
}

int Py_ModuleLoading(const char *name, const char *src, char *err, int cap)
{
    return MakeModule(name, src, err, cap, 1);
}
