/* Test of pyrun.c outside the game. pytest.exe quote Py_Quote, call texts, guards */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdarg.h>
#include "../pyrun.c"

int g_de;
static char g_lastLog[2000];
static int g_logs, g_fail, g_pass;
void Log(const char *fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    _vsnprintf(g_lastLog, sizeof(g_lastLog) - 1, fmt, a);
    va_end(a);
    g_logs++;
    printf("    log: %s\n", g_lastLog);
}
void GtTests(void);
void Check(int ok, const char *what)
{
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    if (ok) g_pass++; else g_fail++;
}
static BYTE g_space[0xC20000];

/* quote */
static void Q(const char *in, int uni, const char *want)
{
    char out[256], t[400];
    int n = Py_Quote(in, uni, out, sizeof(out));
    sprintf(t, "quote %s", want);
    Check(n == (int)strlen(want) && !strcmp(out, want), t);
    if (strcmp(out, want))
        printf("       got %s\n", out);
}
static void QuoteTests(void)
{
    char out[64], all[256], big[1200];
    char *c;
    int i, n, bad = 0;
    Q("abc", 0, "'abc'");
    Q("", 1, "u''");
    Q(NULL, 0, "''");
    Q("a'b\\c\"d", 0, "'a\\'b\\\\c\"d'");
    Q("x\ny\r\tz", 0, "'x\\ny\\x0d\\x09z'");
    Q("Br\xC3\xBC" "cke", 1, "u'Br\\xfccke'");
    Q("Br\xC3\xBC" "cke", 0, "'Br\\xc3\\xbccke'");
    Q("\xE2\x82\xAC", 1, "u'\\u20ac'");
    Q("\xF0\x9F\x98\x80", 1, "u'\\U0001f600'");
    Q("a\xFF" "b\xC3", 1, "u'a\\ufffdb\\ufffd'");
    Q("\xC0\xAF\xED\xA0\x80", 1, "u'\\ufffd\\ufffd\\ufffd\\ufffd\\ufffd'");
    Q("'); import os #", 0, "'\\'); import os #'");
    Q("%s %(x)s", 1, "u'%s %(x)s'");
    Check(Py_Quote("abcdef", 0, out, 8) == 0 && !out[0], "too small buffer -> 0 and empty text");
    Check(Py_Quote("abcdef", 0, out, 9) == 8 && !strcmp(out, "'abcdef'"), "exact buffer fits");
    for (i = 1; i < 256; i++) all[i - 1] = (char)i;
    all[255] = 0;
    n = Py_Quote(all, 0, big, sizeof(big));
    for (i = 1; i < n - 1; i++) {
        if ((BYTE)big[i] < 0x20 || (BYTE)big[i] > 0x7E) bad = 1;
        if (big[i] == '\\') i++;
        else if (big[i] == '\'') bad = 1;
    }
    Check(n > 255 && !bad, "all 255 bytes: printable ASCII only, no bare quote inside");
    c = CallText("run", "n", "a\n'b'");
    Check(c && !strcmp(c, "run('n','a\\n\\'b\\'')"), "call text with two arguments");
    free(c);
    c = CallText("ev", "1+1", NULL);
    Check(c && !strcmp(c, "ev('1+1')"), "call text with one argument");
    free(c);
    Check(!Py_Ready(), "not ready without Py_Install");
    Check(!Py_Exec("x=1", "t", out, sizeof(out)) && out[0], "Py_Exec without interpreter: 0 + text");
    Check(Py_EvalInt("1", -7) == -7, "Py_EvalInt without interpreter: default");
}

/* wic.exe image */
static BYTE *g_file;
static void __cdecl NoImport(void)
{
    printf("  call of an import that this test does not load\n");
    ExitProcess(3);
}
static int LoadImage32(const char *path)
{
    FILE *f = fopen(path, "rb");
    IMAGE_DOS_HEADER *dos;
    IMAGE_NT_HEADERS32 *nt;
    IMAGE_SECTION_HEADER *s;
    IMAGE_IMPORT_DESCRIPTOR *d;
    long n;
    DWORD old, base = 0x400000, i;
    if (!f) { printf("cannot open %s\n", path); return 0; }
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    g_file = (BYTE *)malloc(n);
    if (!g_file || fread(g_file, 1, n, f) != (size_t)n) { fclose(f); return 0; }
    fclose(f);
    dos = (IMAGE_DOS_HEADER *)g_file;
    nt = (IMAGE_NT_HEADERS32 *)(g_file + dos->e_lfanew);
    if (nt->OptionalHeader.ImageBase != base || (DWORD)g_space > base
        || (DWORD)g_space + sizeof(g_space) < base + nt->OptionalHeader.SizeOfImage) {
        printf("image %08lX+%lX does not fit the array at %p\n", nt->OptionalHeader.ImageBase, nt->OptionalHeader.SizeOfImage, g_space);
        return 0;
    }
    if (!VirtualProtect((void *)base, nt->OptionalHeader.SizeOfImage & ~0xFFF, PAGE_EXECUTE_READWRITE, &old)) {
        printf("VirtualProtect %lu\n", GetLastError());
        return 0;
    }
    memcpy((void *)base, g_file, nt->OptionalHeader.SizeOfHeaders);
    s = IMAGE_FIRST_SECTION(nt);
    for (i = 0; i < nt->FileHeader.NumberOfSections; i++)
        memcpy((void *)(base + s[i].VirtualAddress), g_file + s[i].PointerToRawData,
               s[i].SizeOfRawData < s[i].Misc.VirtualSize ? s[i].SizeOfRawData : s[i].Misc.VirtualSize);
    d = (IMAGE_IMPORT_DESCRIPTOR *)(base + nt->OptionalHeader.DataDirectory[1].VirtualAddress);
    for (; d->Name; d++) {
        const char *dll = (const char *)(base + d->Name);
        DWORD *thunk = (DWORD *)(base + d->FirstThunk);
        DWORD *names = (DWORD *)(base + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk));
        HMODULE h = NULL;
        if (_stricmp(dll, "d3dx9_33.dll") && _stricmp(dll, "binkw32.dll") && _stricmp(dll, "mss32.dll"))
            h = LoadLibraryA(dll);
        for (; *names; names++, thunk++) {
            FARPROC p = NULL;
            if (h)
                p = (*names & 0x80000000) ? GetProcAddress(h, (const char *)(*names & 0xFFFF))
                                          : GetProcAddress(h, (const char *)(base + *names + 2));
            *thunk = p ? (DWORD)p : (DWORD)NoImport;
        }
    }
    return 1;
}
static LONG CALLBACK Crash(EXCEPTION_POINTERS *e)
{
    if (e->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION || e->ExceptionRecord->ExceptionCode == 0xC0000374 || e->ExceptionRecord->ExceptionCode == EXCEPTION_STACK_OVERFLOW) {
        DWORD *sp = (DWORD *)e->ContextRecord->Esp;
        int i, k = 0;
        printf("  crash %08lX at %p, stack:", e->ExceptionRecord->ExceptionCode, e->ExceptionRecord->ExceptionAddress);
        for (i = 0; i < 400 && k < 24; i++)
            if (sp[i] > 0x401000 && sp[i] < 0xBEB000) { printf(" %lX", sp[i]); k++; }
        printf("\n");
        fflush(stdout);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
typedef int (__cdecl *F0)(void);
typedef int (__cdecl *F1)(int);
static DWORD g_fakeServer = 1;
static int StartInterpreter(const char *exe)
{
    static const BYTE noFile[] = { 0x33, 0xC0, 0xC3 };          /* xor eax,eax; ret */
    if (!LoadImage32(exe))
        return 0;
    AddVectoredExceptionHandler(1, Crash);
    *(DWORD *)0x00E10E18 = 2;                                   /* _osplatform .. _winminor as 0x554123 sets them */
    *(DWORD *)0x00E10E20 = 0x0600; *(DWORD *)0x00E10E24 = 6; *(DWORD *)0x00E10E28 = 0; *(DWORD *)0x00E10E1C = 6000;
    if (!((F1)0x00569FF9)(1)) { printf("heap init failed\n"); return 0; }
    if (!((F0)0x005629B6)()) { printf("mtinit failed\n"); return 0; }
    if (((F0)0x00569D16)() < 0) { printf("ioinit failed\n"); return 0; }
    if (*(DWORD *)0x00CD2F94)                                   /* as _cinit 0x557F2A */
        (*(void (__cdecl **)(int))0x00CD2F94)(1);
    ((void (__cdecl *)(void))0x0056F876)();
    if (((int (__cdecl *)(DWORD, DWORD))0x00557E5B)(0x00C1B2F4, 0x00C1B318) != 0) { printf("C initializers failed\n"); return 0; }
    memcpy((void *)0x00493080, noFile, sizeof(noFile));
    *(int *)0x00E0F418 = 2;
    Check(*(int *)0x00E0E9EC == 0, "Py_IsInitialized flag is 0 before Py_InitializeEx");
    ((void (__cdecl *)(const char *, const char *))0x004AAB10)("./python", "maps/test/python");   /* Py_SetPath */
    ((void (__cdecl *)(int))0x00494BF0)(0);
    Check(*(int *)0x00E0E9EC == 1, "Py_InitializeEx ran, flag is 1");
    return 1;
}
static int EvIs(const char *expr, const char *want)
{
    char out[600], t[700];
    int ok = Py_EvalStr(expr, out, sizeof(out)) && !strcmp(out, want);
    _snprintf(t, sizeof(t) - 1, "%.120s -> %.200s", expr, out);
    t[sizeof(t) - 1] = 0;
    Check(ok, t);
    return ok;
}
static DWORD WINAPI OtherThread(void *p)
{
    (void)p;
    return (DWORD)Py_Ready();
}
/* errors of the mission's scripts */
static PyObj *Event(const char *fn)
{
    PyObj *f = pPyDict_GetItemStr(pPyModule_GetDict(pPyImport_AddModule("__main__")), fn), *r;
    r = ((PyObj *(__cdecl *)(PyObj *, PyObj *))0x0049BF70)(f, NULL);
    ((void (__cdecl *)(void))0x00971F40)();
    return r;
}
static void ScriptErrTests(void)
{
    static const BYTE cut[] = { 0x8B, 0xE5, 0x5D, 0xC3 };
    PyObj *d = pPyModule_GetDict(pPyImport_AddModule("__main__"));
    int n = g_logs, i;
    memcpy((void *)0x00971F46, cut, 4);
    Check(pPyRun_StringFlags("exec compile(\"\"\"def heli():\n  g = None\n  g.HoldFire(True)\ndef start():\n  heli()\ndef bad():\n  raise ValueError('no unit')\ndef odd():\n  raise 'text'\ndef none(): pass\ndef deep(n=300):\n  if n: deep(n-1)\n  else: 1/0\n\"\"\", 'maps/ustown4/python/server.py', 'exec')\n",
          PY_FILE_INPUT, d, d, NULL) != NULL, "a mission script");
    Event("start");
    Check(g_logs == n + 1 && !strcmp(g_lastLog, "Mission script: error AttributeError: 'NoneType' object has no attribute 'HoldFire' [server.py:3 heli < server.py:5 start]"), g_lastLog);
    Check(*(DWORD *)(*(DWORD *)PY_TSTATE + 0x28) != 0, "the error stays for the game's handler"); pPyErr_Clear();
    for (i = 0; i < 50; i++) { Event("start"); pPyErr_Clear(); }
    Check(g_logs == n + 1, "the same one only once");
    Event("bad"); Check(g_logs == n + 2 && !strcmp(g_lastLog, "Mission script: error ValueError: no unit [server.py:7 bad]"), g_lastLog); pPyErr_Clear();
    Event("odd"); Check(g_logs == n + 3 && strstr(g_lastLog, "[server.py:9 odd]"), g_lastLog); pPyErr_Clear();
    Event("deep"); Check(g_logs == n + 4 && strstr(g_lastLog, "ZeroDivisionError") && strstr(g_lastLog, "server.py:13 deep < server.py:12 deep"), g_lastLog); pPyErr_Clear();
    Event("none"); Check(g_logs == n + 4 && !*(DWORD *)(*(DWORD *)PY_TSTATE + 0x28), "no error: nothing");
}

static void InterpTests(void)
{
    char err[800], out[64], *big;
    int i, n, logs;
    DWORD code = 9;
    HANDLE h;
    Check(Py_Install() == 1, "Py_Install: code bytes match");
    Check(!Py_Ready(), "not ready without a server object");
    Check(!Py_Exec("x=1", "early", err, sizeof(err)), "Py_Exec refused then");
    Check(Py_ModuleLoading("wf_early", "v = 5\n", err, sizeof(err)), "Py_ModuleLoading works then");
    *(DWORD *)PY_SERVER = (DWORD)&g_fakeServer;
    Check(Py_Ready() == 1, "ready with a server object");
    *(LONG *)0x00EA9E30 = 1;
    Check(!Py_Ready(), "not ready while the loading thread runs");
    *(LONG *)0x00EA9E30 = 0;
    h = CreateThread(NULL, 0, OtherThread, NULL, 0, NULL);
    if (h) { WaitForSingleObject(h, INFINITE); GetExitCodeThread(h, &code); CloseHandle(h); }
    Check(code == 0, "not ready on another thread");

    EvIs("1+1", "2");
    EvIs("__import__('sys').version.split()[0]", "2.4.1");
    EvIs("__import__('wf_early').v", "5");
    EvIs("u'Br\\xfccke \\u20ac'", "Br\xC3\xBC" "cke \xE2\x82\xAC");
    EvIs("None", "None");
    Check(Py_Exec("a = 3\ndef f(x):\n\treturn x * a\nclass K:\n\tdef m(self): return [i for i in range(3)]\nb = f(14)\n", "source", err, sizeof(err)),
          "Py_Exec compiles functions, classes, tabs");
    Check(Py_EvalInt("b", -1) == 42, "Py_EvalInt b == 42");
    EvIs("K().m()", "[0, 1, 2]");
    Check(Py_Exec("if 1:\r\n  c = 7\r\n  d = '''x\r\ny'''", "crlf", err, sizeof(err)) && Py_EvalInt("c", 0) == 7, "CRLF source without a last line end");
    Check(Py_EvalInt("True", 5) == 1 && Py_EvalInt("2.9", 5) == 2 && Py_EvalInt("10**12", 5) != 5 && Py_EvalInt("'x'", 5) == 5, "Py_EvalInt of bool, float, long, text");

    Check(!Py_Exec("def g():\n  return 1/0\ndef h():\n  g()\nh()\n", "bad", err, sizeof(err)), "exception -> 0");
    printf("       %s\n", err);
    Check(!strcmp(err, "ZeroDivisionError: integer division or modulo by zero [bad:2 g < bad:4 h < bad:5 ?]"), "text with file, line and function");
    Check(!Py_Exec("x = = 1\n", "syn", err, sizeof(err)) && strstr(err, "SyntaxError") && strstr(err, "line 1"), err);
    Check(!Py_Exec("raise SystemExit\n", "quit", err, sizeof(err)) && strstr(err, "SystemExit"), "SystemExit is caught (PyErr_Print would end the process)");
    Check(!Py_Exec("raise 'old string exception'\n", "strexc", err, sizeof(err)), err);
    Check(!Py_Exec("class E(Exception):\n  def __str__(s): raise ValueError\nraise E()\n", "badstr", err, sizeof(err)) && strstr(err, "E"), err);
    Check(!Py_Exec("raise ValueError(u'\\xfc\\u20ac')\n", "uni", err, sizeof(err)) && strstr(err, "ValueError"), err);
    Check(!Py_Exec("import os\n", "noos", err, sizeof(err)) && strstr(err, "ImportError"), err);
    Check(!Py_Exec("def r(): r()\nr()\n", "deep", err, sizeof(err)) && strstr(err, "RuntimeError"), "endless recursion is caught");
    Check(!Py_EvalStr("nosuchname", out, sizeof(out)) && !out[0], "Py_EvalStr of an unknown name: 0 and empty");
    Check(Py_EvalInt("1+1", 0) == 2, "works on after all these errors");
    Check(!pPyDict_GetItemStr(pPyModule_GetDict(pPyImport_AddModule("sys")), "last_type"), "no PyErr_Print was used");

    Check(Py_Module("wf_rt", "import sys\nstate = 'on'\ndef tick(n):\n    global state\n    state = 't%d' % n\n", err, sizeof(err)), "Py_Module");
    Check(Py_Exec("import wf_rt\nwf_rt.tick(12)\n", "use", err, sizeof(err)), "import of the new module");
    EvIs("wf_rt.state", "t12");
    Check(!Py_Module("wf_rt", "state = 'broken'\nraise KeyError('k')\n", err, sizeof(err)) && strstr(err, "KeyError") && strstr(err, "wf_rt.py:2"), err);
    EvIs("__import__('sys').modules['wf_rt'].state", "t12");
    Check(!Py_Module("wf_new", "def (\n", err, sizeof(err)), err);
    EvIs("'wf_new' in __import__('sys').modules", "False");
    Check(Py_Module("wf_rt", "state = 'new'\n", err, sizeof(err)), "replace a module");
    EvIs("__import__('wf_rt').state", "new");

    n = 300000;
    big = (char *)malloc(n + 100);
    if (big) {
        int k = sprintf(big, "t = 0\n");
        for (i = 0; k < n; i++)
            k += sprintf(big + k, "def big%d(x):\n\treturn 'it\\'s \\\\ %d' # comment\n", i, i);
        Check(Py_Exec(big, "big", err, sizeof(err)), "300 KB source");
        sprintf(out, "big%d(0)", i - 1);
        Check(Py_EvalStr(out, err, sizeof(err)), err);
        free(big);
    }
    Check(Py_EvalStr("'x' * 5000", out, sizeof(out)) && strlen(out) == sizeof(out) - 1, "long result is cut to the buffer");

    {
        PyObj *t, *v, *tb;
        pPyRun_StringFlags("{}['kk']", PY_EVAL_INPUT, HostDict(), HostDict(), NULL);
        Check(*(DWORD *)(*(DWORD *)PY_TSTATE + 0x28) != 0, "pending error made");
        Check(Py_EvalInt("5", 0) == 5 && *(DWORD *)(*(DWORD *)PY_TSTATE + 0x28) != 0, "it is still there after Py_EvalInt");
        pPyErr_Fetch(&t, &v, &tb);
    }
    logs = g_logs;
    for (i = 0; i < 1500; i++)
        Py_EvalInt("nix", 0);
    Check(g_logs - logs <= 5, "1500 equal errors give at most 5 log lines");
    logs = Py_EvalInt("len(__import__('gc').get_objects())", 0);
    for (i = 0; i < 2000; i++) {
        Py_Exec("zz = [1, 2, 3]\n", "loop", NULL, 0);
        Py_EvalStr("zz", out, sizeof(out));
        if (i % 20 == 0) Py_Exec("1/0\n", "loop2", NULL, 0);
    }
    n = Py_EvalInt("len(__import__('gc').get_objects())", 0);
    printf("       objects before/after 4100 calls: %d / %d\n", logs, n);
    Check(n - logs < 50, "no object leak");

    /* mission change */
    ((void (__cdecl *)(void))0x00494950)();                     /* Py_Finalize */
    Check(!Py_Ready() && !Py_Exec("x=1", "t", err, sizeof(err)), "after Py_Finalize: not ready, refused");
    ((void (__cdecl *)(int))0x00494BF0)(0);
    Check(Py_Ready() == 1, "new interpreter: ready");
    EvIs("filter(lambda k: not k.startswith('__'), globals().keys())", "[]");
    Check(Py_Exec("again = 1\n", "again", err, sizeof(err)) && Py_EvalInt("again", 0) == 1, "host module is made again by itself");

    ScriptErrTests();

    /* crash inside */
    {
        BYTE save[2], *p = (BYTE *)0x004E6F80;                  /* PyEval_EvalCodeEx */
        memcpy(save, p, 2);
        p[0] = 0x0F; p[1] = 0x0B;                               /* ud2 */
        Check(!Py_Exec("x = 1\n", "crash", err, sizeof(err)), err);
        memcpy(p, save, 2);
        Check(!Py_Ready(), "not ready after a crash inside");
        *(DWORD *)(*(DWORD *)PY_TSTATE + 8) = 0;
        ((void (__cdecl *)(void))0x00494950)();
        g_space[0] = 0;
        *(DWORD *)PY_SERVER = (DWORD)&g_fakeServer + 4;
        ((void (__cdecl *)(int))0x00494BF0)(0);
        Check(Py_Ready() && Py_EvalInt("6*7", 0) == 42, "next interpreter works again");
    }
}

/* script mode */
static const char k_importer[] =
    "import sys\n"
    "import marshal\n"
    "data = {}\n"
    "source = {}\n"
    "class Finder(object):\n"
    "    def find_module(self, name, path=None):\n"
    "        if name in source or name in data or name + '.__init__' in data:\n"
    "            return self\n"
    "        return None\n"
    "    def load_module(self, name):\n"
    "        new = type(sys)(name)\n"
    "        new.__loader__ = self\n"
    "        key = name\n"
    "        if name + '.__init__' in data:\n"
    "            key = name + '.__init__'\n"
    "            new.__path__ = []\n"
    "        sys.modules[name] = new\n"
    "        try:\n"
    "            if name in source:\n"
    "                new.__file__ = name + '.py'\n"
    "                exec compile(source[name], name + '.py', 'exec') in new.__dict__\n"
    "            else:\n"
    "                new.__file__ = name + '.pyo'\n"
    "                exec marshal.loads(data[key][8:]) in new.__dict__\n"
    "        except:\n"
    "            del sys.modules[name]\n"
    "            raise\n"
    "        return sys.modules[name]\n"
    "sys.meta_path.append(Finder())\n";
static BYTE *ReadAll(const char *path, DWORD *n)
{
    FILE *f = fopen(path, "rb");
    BYTE *b;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); *n = ftell(f); fseek(f, 0, SEEK_SET);
    b = (BYTE *)calloc(1, *n + 1);
    if (b && fread(b, 1, *n, f) != *n) { free(b); b = NULL; }
    fclose(f);
    return b;
}
static int Feed(const char *dict, const char *name, const BYTE *b, DWORD n)
{
    char *src = (char *)malloc(n * 4 + 400), *p = src;
    char err[400];
    DWORD i;
    int r;
    if (!src) return 0;
    p += sprintf(p, "import _wf_imp\n_wf_imp.%s['%s'] = '", dict, name);
    for (i = 0; i < n; i++) { sprintf(p, "\\x%02x", b[i]); p += 4; }
    strcpy(p, "'\n");
    r = Py_Exec(src, name, err, sizeof(err));
    if (!r) printf("  %s: %s\n", name, err);
    free(src);
    return r;
}
static int FeedDir(const char *dir, const char *prefix)
{
    char pat[MAX_PATH], path[MAX_PATH], name[MAX_PATH];
    WIN32_FIND_DATAA d;
    HANDLE h;
    int n = 0;
    _snprintf(pat, MAX_PATH - 1, "%s\\*", dir); pat[MAX_PATH - 1] = 0;
    h = FindFirstFileA(pat, &d);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        size_t l = strlen(d.cFileName);
        if (d.cFileName[0] == '.' || (d.cFileName[0] == '_' && d.cFileName[1] != '_')) continue;
        _snprintf(path, MAX_PATH - 1, "%s\\%s", dir, d.cFileName); path[MAX_PATH - 1] = 0;
        if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            _snprintf(name, MAX_PATH - 1, "%s%s.", prefix, d.cFileName); name[MAX_PATH - 1] = 0;
            n += FeedDir(path, name);
        } else if (l > 4 && !_stricmp(d.cFileName + l - 4, ".pyo")) {
            DWORD size;
            BYTE *b = ReadAll(path, &size);
            _snprintf(name, MAX_PATH - 1, "%s%.*s", prefix, (int)(l - 4), d.cFileName); name[MAX_PATH - 1] = 0;
            if (b && strcmp(name, "wicg") && strcmp(name, "wicp") && strcmp(name, "base")) n += Feed("data", name, b, size);
            free(b);
        }
    } while (FindNextFileA(h, &d));
    FindClose(h);
    return n;
}
static void ScriptMode(int argc, char **argv)
{
    static char err[4000];
    int i, n;
    Py_Install();
    *(DWORD *)PY_SERVER = (DWORD)&g_fakeServer;
    Check(Py_Module("_wf_imp", k_importer, err, sizeof(err)), "importer");
    n = FeedDir(argv[3], "");
    printf("       %d modules of the game's toolkit\n", n);
    for (i = 4; i < argc; i++) {
        const char *s = strrchr(argv[i], '\\'), *t = strrchr(argv[i], '/');
        char name[100];
        DWORD size = 0;
        BYTE *b = ReadAll(argv[i], &size);
        if (t > s) s = t;
        s = s ? s + 1 : argv[i];
        _snprintf(name, 99, "%s", s); name[99] = 0;
        if (strrchr(name, '.')) *strrchr(name, '.') = 0;
        if (!b) { Check(0, argv[i]); return; }
        if (i < argc - 1) Feed("source", name, b, size);
        else Check(Py_Exec((char *)b, name, err, sizeof(err)), err[0] ? err : argv[i]);
    }
    if (Py_EvalStr("'\\n'.join(__import__('__main__').__dict__.get('report', []))", err, sizeof(err)) && err[0]) printf("%s\n", err);
    Check(Py_EvalInt("len([x for x in __import__('__main__').__dict__.get('report', []) if x.find('FAIL') >= 0])", 1) == 0, "no FAIL in the report");
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc >= 2 && !strcmp(argv[1], "quote"))
        QuoteTests();
    else if (argc >= 3 && !strcmp(argv[1], "dump")) {
        FILE *f = fopen(argv[2], "wb");
        if (!f) return 2;
        fwrite(k_host, 1, sizeof(k_host) - 1, f);
        fclose(f);
        return 0;
    } else if (argc >= 3 && !strcmp(argv[1], "interp")) {
        if (!StartInterpreter(argv[2])) return 2;
        InterpTests();
    } else if (argc >= 5 && !strcmp(argv[1], "script")) {
        if (!StartInterpreter(argv[2])) return 2;
        ScriptMode(argc, argv);
    } else if (argc >= 3 && !strcmp(argv[1], "text")) {
        if (!StartInterpreter(argv[2])) return 2;
        GtTests();
    } else if (argc >= 4 && !strcmp(argv[1], "run")) {
        FILE *f = fopen(argv[3], "rb");
        static char src[1 << 20], err[2000];
        size_t n;
        if (!f || !StartInterpreter(argv[2])) return 2;
        n = fread(src, 1, sizeof(src) - 1, f);
        src[n] = 0;
        fclose(f);
        Py_Install();
        *(DWORD *)PY_SERVER = (DWORD)&g_fakeServer;
        Check(Py_Exec(src, argv[3], err, sizeof(err)), err[0] ? err : "source ran without an exception");
    } else {
        printf("usage: pytest quote | dump <file> | interp <wic.exe> | text <wic.exe> | script <wic.exe> <pyoDir> <a.py> ... | run <wic.exe> <file.py>\n");
        return 2;
    }
    printf("%d ok, %d failed\n", g_pass, g_fail);
    return g_fail != 0;
}
