/* Test harness for mod_limits.c "AllUnits" (all unit types like multiplayer) outside the game */
#include "../mod_limits.c"
int Map_IsCustom(void) { return 0; }   /* mapstart.c */
int Mate_Running(void) { return 0; }   /* costory.c */

int g_de;
BYTE g_cheatActive;
static char s_log[1 << 15];

void Log(const char *fmt, ...)
{
    char line[600];
    va_list a;
    va_start(a, fmt);
    _vsnprintf(line, sizeof(line) - 1, fmt, a);
    line[sizeof(line) - 1] = 0;
    va_end(a);
    printf("  log: %s\n", line);
    if (strlen(s_log) + strlen(line) + 2 < sizeof(s_log)) {
        strcat(s_log, line);
        strcat(s_log, "\n");
    }
}
BOOL Cheat_JmpPatch(DWORD va, void *target, const BYTE *expect, SIZE_T n, const char *what) { return TRUE; }
BOOL PatchCall(DWORD va, void *target, const BYTE *expect, SIZE_T n, const char *what) { return TRUE; }
void Cheat_Msg(DWORD ms, const wchar_t *fmt, ...) { (void)ms; (void)fmt; }

/* the snapshot */
typedef struct { DWORD role; int cost, kind; } TCost;
typedef struct {
    int id;
    DWORD hash;
    int team, occ, left;
    const wchar_t *name;
    int nc;
    TCost c[6];
    int nb;
    DWORD b[4];
} TRow;
static const TRow k_rows[] = {
    { 1, 0x5FA90720, 0, 0, 0, L"------- Normale Einheiten -------", 0, { { 0 } }, 0, { 0 } },
    { 2, 0x4E9E0729, 3, 0, 0, L"UdSSR - Gewehrsch\u00FCtze", 0, { { 0 } }, 0, { 0 } },
    { 3, 0xCE850C3B, 3, 0, 0, L"UdSSR - Luftlande-Infanterie", 0, { { 0 } }, 0, { 0 } },
    { 4, 0x95380A50, 3, 0, 0, L"UdSSR - MG-Sch\u00FCtze", 0, { { 0 } }, 0, { 0 } },
    { 5, 0x475006AF, 3, 0, 0, L"UdSSR - Sanit\u00E4ter", 0, { { 0 } }, 0, { 0 } },
    { 6, 0x9FD60AA5, 3, 0, 0, L"UdSSR - Sanit\u00E4ter", 0, { { 0 } }, 0, { 0 } },
    { 7, 0x5DCA07E7, 3, 0, 0, L"UdSSR - Panzerabwehrsoldat", 0, { { 0 } }, 0, { 0 } },
    { 8, 0x755808F9, 3, 0, 0, L"UdSSR - Flak-Soldat", 0, { { 0 } }, 0, { 0 } },
    { 9, 0xABBB0B22, 3, 2, 0, L"UdSSR - Panzerabwehr-Infanterie", 2, { { 0x0E0002CB, 800, 0 }, { 0x0B230275, 800, 0 } }, 3, { 0x1ABF03DF, 0x10E00313, 0x0AE8026E } },
    { 10, 0x96400A75, 3, 2, 0, L"UdSSR - Infanterie", 5, { { 0x0E0002CB, 650, 1 }, { 0x1ABF03DF, 850, 2 }, { 0x10E00313, 1000, 3 }, { 0x0AE8026E, 1000, 3 }, { 0x0B230275, 650, 0 } }, 0, { 0 } },
    { 11, 0x4EEF073E, 3, 1, 0, L"UdSSR - Scharfsch\u00FCtze", 2, { { 0x0E0002CB, 500, 0 }, { 0x0B230275, 500, 0 } }, 3, { 0x10E00313, 0x0AE8026E, 0x1ABF03DF } },
    { 12, 0x960C0A5C, 3, 0, 0, L"UdSSR - Luftlande-Infanterieeinheit", 0, { { 0 } }, 0, { 0 } },
    { 13, 0x3FBA05DE, 3, 3, 0, L"UdSSR - Schwerer Panzer", 2, { { 0x10E00313, 1200, 0 }, { 0x0B230275, 1200, 0 } }, 3, { 0x0E0002CB, 0x1ABF03DF, 0x0AE8026E } },
    { 14, 0x39DA0589, 3, 2, 0, L"UdSSR - Mittelschwerer Panzer", 5, { { 0x10E00313, 800, 1 }, { 0x0E0002CB, 1000, 2 }, { 0x1ABF03DF, 1200, 3 }, { 0x0AE8026E, 1200, 3 }, { 0x0B230275, 800, 0 } }, 0, { 0 } },
    { 15, 0x4738069D, 3, 2, 0, L"UdSSR - Leichter Panzer", 2, { { 0x10E00313, 600, 0 }, { 0x0B230275, 600, 0 } }, 3, { 0x0E0002CB, 0x1ABF03DF, 0x0AE8026E } },
    { 16, 0x4719067E, 3, 1, 0, L"UdSSR - Transportwagen", 5, { { 0x10E00313, 750, 1 }, { 0x1ABF03DF, 1100, 3 }, { 0x0E0002CB, 1000, 2 }, { 0x0AE8026E, 1100, 3 }, { 0x0B230275, 750, 0 } }, 0, { 0 } },
    { 17, 0x46EA065D, 3, 2, 0, L"UdSSR - Amphibientransporter", 5, { { 0x10E00313, 650, 1 }, { 0x1ABF03DF, 1000, 3 }, { 0x0E0002CB, 850, 2 }, { 0x0AE8026E, 1000, 3 }, { 0x0B230275, 650, 0 } }, 0, { 0 } },
    { 18, 0x5B02077E, 3, 2, 0, L"UdSSR - Schwere Artillerie", 2, { { 0x1ABF03DF, 1900, 0 }, { 0x0B230275, 1900, 0 } }, 3, { 0x0E0002CB, 0x10E00313, 0x0AE8026E } },
    { 19, 0x62B807D7, 3, 1, 0, L"UdSSR - Mittelschwere Artillerie", 5, { { 0x0AE8026E, 1400, 3 }, { 0x1ABF03DF, 900, 1 }, { 0x10E00313, 1200, 2 }, { 0x0E0002CB, 1200, 2 }, { 0x0B230275, 900, 0 } }, 0, { 0 } },
    { 20, 0x72B60889, 3, 2, 0, L"UdSSR - Schweres Flak-Fahrzeug", 2, { { 0x1ABF03DF, 900, 0 }, { 0x0B230275, 900, 0 } }, 3, { 0x0E0002CB, 0x10E00313, 0x0AE8026E } },
    { 21, 0x6DA4088A, 3, 2, 0, L"UdSSR - Mittelschweres Flak-Fahrzeug", 5, { { 0x0AE8026E, 1000, 3 }, { 0x10E00313, 1000, 3 }, { 0x1ABF03DF, 650, 1 }, { 0x0E0002CB, 850, 2 }, { 0x0B230275, 650, 0 } }, 0, { 0 } },
    { 22, 0x5E0507FA, 3, 1, 0, L"UdSSR - Sprengpionier", 5, { { 0x1ABF03DF, 600, 1 }, { 0x0E0002CB, 600, 1 }, { 0x0B230275, 600, 0 }, { 0x10E00313, 900, 3 }, { 0x0AE8026E, 900, 3 } }, 0, { 0 } },
    { 23, 0x400005E1, 3, 3, 0, L"UdSSR - Reparaturpanzer", 2, { { 0x1ABF03DF, 900, 0 }, { 0x0B230275, 900, 0 } }, 3, { 0x0E0002CB, 0x10E00313, 0x0AE8026E } },
    { 24, 0x4C930660, 3, 2, 0, L"UdSSR - Truppentransporter", 5, { { 0x0E0002CB, 550, 1 }, { 0x10E00313, 700, 2 }, { 0x0AE8026E, 850, 3 }, { 0x1ABF03DF, 550, 1 }, { 0x0B230275, 550, 0 } }, 0, { 0 } },
    { 25, 0x64A20789, 3, 2, 0, L"UdSSR - Transport-LKW", 2, { { 0x0E0002CB, 300, 0 }, { 0x0B230275, 300, 0 } }, 3, { 0x10E00313, 0x0AE8026E, 0x1ABF03DF } },
    { 26, 0x536D06B1, 3, 3, 0, L"UdSSR - Schwerer Kampfhubschrauber", 2, { { 0x0AE8026E, 1200, 0 }, { 0x0B230275, 1200, 0 } }, 3, { 0x0E0002CB, 0x1ABF03DF, 0x10E00313 } },
    { 27, 0x6B6F083D, 3, 3, 0, L"UdSSR - Mittelschwerer Kampfhubschrauber", 5, { { 0x0AE8026E, 900, 1 }, { 0x0E0002CB, 1200, 2 }, { 0x10E00313, 1400, 3 }, { 0x1ABF03DF, 1400, 3 }, { 0x0B230275, 900, 0 } }, 0, { 0 } },
    { 28, 0x54B3073B, 3, 2, 0, L"UdSSR - Transporthubschrauber", 5, { { 0x0AE8026E, 650, 1 }, { 0x10E00313, 1000, 3 }, { 0x1ABF03DF, 1000, 3 }, { 0x0E0002CB, 850, 2 }, { 0x0B230275, 650, 0 } }, 0, { 0 } },
    { 29, 0x84630944, 3, 2, 0, L"UdSSR - Sp\u00E4hhubschrauber", 5, { { 0x0AE8026E, 600, 1 }, { 0x0E0002CB, 800, 2 }, { 0x1ABF03DF, 900, 3 }, { 0x10E00313, 900, 3 }, { 0x0B230275, 600, 0 } }, 0, { 0 } },
    { 30, 0xDCB20C4D, 3, 2, 0, L"UdSSR - Sp\u00E4hhubschrauber", 5, { { 0x0AE8026E, 600, 1 }, { 0x0E0002CB, 800, 2 }, { 0x1ABF03DF, 900, 3 }, { 0x10E00313, 900, 3 }, { 0x0B230275, 600, 0 } }, 0, { 0 } },
    { 31, 0x0E970333, 1, 0, 0, L"US - Gewehrsch\u00FCtze", 0, { { 0 } }, 0, { 0 } },
    { 32, 0x5B000845, 1, 0, 0, L"US - Luftlande-Infanterie", 0, { { 0 } }, 0, { 0 } },
    { 33, 0x38A0068B, 1, 0, 0, L"US - MG-Sch\u00FCtze", 0, { { 0 } }, 0, { 0 } },
    { 34, 0x0CA502EA, 1, 0, 0, L"US - Sanit\u00E4ter", 0, { { 0 } }, 0, { 0 } },
    { 35, 0x3F7906E0, 1, 0, 0, L"US - Sanit\u00E4ter", 0, { { 0 } }, 0, { 0 } },
    { 36, 0x17D00422, 1, 0, 0, L"US - Panzerabwehrsoldat", 0, { { 0 } }, 0, { 0 } },
    { 37, 0x240F0534, 1, 0, 0, L"US - Flak-Soldat", 0, { { 0 } }, 0, { 0 } },
    { 38, 0x4799075D, 1, 2, 0, L"US - Panzerabwehr-Infanterie", 2, { { 0x0E0002CB, 800, 0 }, { 0x0B230275, 800, 0 } }, 3, { 0x1ABF03DF, 0x10E00313, 0x0AE8026E } },
    { 39, 0x39A806B0, 1, 2, 0, L"US - Infanterie", 5, { { 0x0E0002CB, 650, 1 }, { 0x1ABF03DF, 1000, 2 }, { 0x10E00313, 1300, 3 }, { 0x0AE8026E, 1300, 3 }, { 0x0B230275, 650, 0 } }, 0, { 0 } },
    { 40, 0x107F0379, 1, 1, 0, L"US - Scharfsch\u00FCtze", 2, { { 0x0E0002CB, 500, 0 }, { 0x0B230275, 500, 2 } }, 3, { 0x10E00313, 0x0AE8026E, 0x1ABF03DF } },
    { 41, 0x39740697, 1, 0, 0, L"US - Luftlande-Infanterie", 0, { { 0 } }, 0, { 0 } },
    { 42, 0x2BDF05B3, 1, 3, 0, L"US - Schwerer Panzer", 2, { { 0x10E00313, 1200, 0 }, { 0x0B230275, 1200, 0 } }, 3, { 0x0E0002CB, 0x1ABF03DF, 0x0AE8026E } },
    { 43, 0x0ACD022F, 1, 2, 0, L"US - Mittelschwerer Panzer", 5, { { 0x10E00313, 800, 1 }, { 0x0E0002CB, 1200, 2 }, { 0x1ABF03DF, 1500, 3 }, { 0x0AE8026E, 1500, 3 }, { 0x0B230275, 800, 2 } }, 0, { 0 } },
    { 44, 0x184F0436, 1, 2, 0, L"US - Leichter Panzer", 2, { { 0x10E00313, 600, 0 }, { 0x0B230275, 600, 2 } }, 3, { 0x0E0002CB, 0x1ABF03DF, 0x0AE8026E } },
    { 45, 0x260304FE, 1, 2, 0, L"US - Transportwagen", 5, { { 0x10E00313, 750, 1 }, { 0x1ABF03DF, 1400, 3 }, { 0x0E0002CB, 1100, 2 }, { 0x0AE8026E, 1400, 3 }, { 0x0B230275, 750, 0 } }, 0, { 0 } },
    { 46, 0x10D202D9, 1, 2, 0, L"US - Amphibientransporter", 5, { { 0x10E00313, 650, 1 }, { 0x1ABF03DF, 1300, 3 }, { 0x0E0002CB, 1000, 2 }, { 0x0AE8026E, 1300, 3 }, { 0x0B230275, 650, 2 } }, 0, { 0 } },
    { 47, 0x088F01EE, 1, 2, 0, L"US - Schwere Artillerie", 2, { { 0x1ABF03DF, 1900, 0 }, { 0x0B230275, 1900, 0 } }, 3, { 0x0E0002CB, 0x10E00313, 0x0AE8026E } },
    { 48, 0x20EC04C1, 1, 2, 0, L"US - Mittelschwere Artillerie", 5, { { 0x0AE8026E, 1800, 3 }, { 0x1ABF03DF, 900, 1 }, { 0x10E00313, 1350, 2 }, { 0x0E0002CB, 1350, 2 }, { 0x0B230275, 900, 2 } }, 0, { 0 } },
    { 49, 0x162E0343, 1, 2, 0, L"US - Schweres Flak-Fahrzeug", 2, { { 0x1ABF03DF, 900, 0 }, { 0x0B230275, 900, 2 } }, 3, { 0x0E0002CB, 0x10E00313, 0x0AE8026E } },
    { 50, 0x088D01EF, 1, 2, 0, L"US - Mittelschweres Flak-Fahrzeug", 5, { { 0x0AE8026E, 1300, 3 }, { 0x10E00313, 1300, 3 }, { 0x1ABF03DF, 650, 1 }, { 0x0E0002CB, 1100, 2 }, { 0x0B230275, 650, 2 } }, 0, { 0 } },
    { 51, 0x180B0435, 1, 1, 0, L"US - Sprengpionier", 3, { { 0x1ABF03DF, 600, 1 }, { 0x0E0002CB, 800, 2 }, { 0x0B230275, 600, 2 } }, 2, { 0x10E00313, 0x0AE8026E } },
    { 52, 0x176003BF, 1, 3, 0, L"US - Reparaturpanzer", 2, { { 0x1ABF03DF, 900, 0 }, { 0x0B230275, 900, 0 } }, 3, { 0x0E0002CB, 0x10E00313, 0x0AE8026E } },
    { 53, 0x0E9802D3, 1, 2, 0, L"US - Truppentransporter", 5, { { 0x0E0002CB, 550, 1 }, { 0x10E00313, 900, 2 }, { 0x0AE8026E, 1100, 3 }, { 0x1ABF03DF, 550, 1 }, { 0x0B230275, 550, 2 } }, 0, { 0 } },
    { 54, 0x1FCE048F, 1, 2, 0, L"US - Transport-LKW", 2, { { 0x0E0002CB, 300, 0 }, { 0x0B230275, 300, 2 } }, 3, { 0x10E00313, 0x0AE8026E, 0x1ABF03DF } },
    { 55, 0x1A090432, 1, 3, 0, L"US - Schwerer Kampfhubschrauber", 2, { { 0x0AE8026E, 1200, 0 }, { 0x0B230275, 1200, 0 } }, 3, { 0x0E0002CB, 0x1ABF03DF, 0x10E00313 } },
    { 56, 0x3A380676, 1, 2, 0, L"US - Mittelschwerer Kampfhubschrauber", 5, { { 0x0AE8026E, 900, 1 }, { 0x0E0002CB, 1400, 2 }, { 0x10E00313, 1800, 3 }, { 0x1ABF03DF, 1800, 3 }, { 0x0B230275, 900, 0 } }, 0, { 0 } },
    { 57, 0x2BEC058C, 1, 3, 0, L"US - Transporthubschrauber", 5, { { 0x0AE8026E, 650, 1 }, { 0x10E00313, 1300, 3 }, { 0x1ABF03DF, 1300, 3 }, { 0x0E0002CB, 1000, 2 }, { 0x0B230275, 650, 2 } }, 0, { 0 } },
    { 58, 0x2775053E, 1, 2, 0, L"US - Sp\u00E4hhubschrauber", 5, { { 0x0AE8026E, 600, 1 }, { 0x0E0002CB, 1000, 2 }, { 0x1ABF03DF, 1800, 3 }, { 0x10E00313, 1800, 3 }, { 0x0B230275, 600, 2 } }, 0, { 0 } },
    { 59, 0x972D0AF7, 0, 0, 0, L"US - MG-Befestigung", 0, { { 0 } }, 0, { 0 } },
    { 60, 0x822E0A32, 0, 0, 0, L"US - Panzerabwehr-Befestigung", 0, { { 0 } }, 0, { 0 } },
    { 61, 0x77D709C0, 0, 0, 0, L"US - Flak-Befestigung", 0, { { 0 } }, 0, { 0 } },
    { 62, 0x15EB03EE, 2, 0, 0, L"NATO - Gewehrsch\u00FCtze", 0, { { 0 } }, 0, { 0 } },
    { 63, 0x6BD30900, 2, 0, 0, L"NATO - Luftlande-Infanterie", 0, { { 0 } }, 0, { 0 } },
    { 64, 0x42AD0715, 2, 0, 0, L"NATO - MG-Sch\u00FCtze", 0, { { 0 } }, 0, { 0 } },
    { 65, 0x11D80374, 2, 0, 0, L"NATO - Sanit\u00E4ter", 0, { { 0 } }, 0, { 0 } },
    { 66, 0x4A10076A, 2, 0, 0, L"NATO - Sanit\u00E4ter", 0, { { 0 } }, 0, { 0 } },
    { 67, 0x1EA104AC, 2, 0, 0, L"NATO - Panzerabwehrsoldat", 0, { { 0 } }, 0, { 0 } },
    { 68, 0x61650866, 2, 0, 0, L"NATO - Panzerabwehrsoldat", 0, { { 0 } }, 0, { 0 } },
    { 69, 0x2C7E05BE, 2, 0, 0, L"NATO - Flak-Soldat", 0, { { 0 } }, 0, { 0 } },
    { 70, 0x52BA07E7, 2, 2, 0, L"NATO - Panzerabwehr-Infanterie", 2, { { 0x0E0002CB, 800, 0 }, { 0x0B230275, 800, 0 } }, 3, { 0x1ABF03DF, 0x10E00313, 0x0AE8026E } },
    { 71, 0x43B5073A, 2, 2, 0, L"NATO - Infanterie", 5, { { 0x0E0002CB, 650, 1 }, { 0x1ABF03DF, 1000, 2 }, { 0x10E00313, 1300, 3 }, { 0x0AE8026E, 1300, 3 }, { 0x0B230275, 650, 0 } }, 0, { 0 } },
    { 72, 0x163C0403, 2, 1, 0, L"NATO - Scharfsch\u00FCtze", 2, { { 0x0E0002CB, 500, 0 }, { 0x0B230275, 500, 2 } }, 3, { 0x1ABF03DF, 0x10E00313, 0x0AE8026E } },
    { 73, 0x43810721, 2, 0, 0, L"NATO - Luftlande-Infanterie", 0, { { 0 } }, 0, { 0 } },
    { 74, 0x3BC20678, 2, 3, 0, L"NATO - Schwerer Panzer", 2, { { 0x10E00313, 1200, 0 }, { 0x0B230275, 1200, 0 } }, 3, { 0x0E0002CB, 0x1ABF03DF, 0x0AE8026E } },
    { 75, 0x3BB6068A, 2, 2, 0, L"NATO - Mittelschwerer Panzer", 5, { { 0x10E00313, 800, 1 }, { 0x0E0002CB, 1200, 2 }, { 0x1ABF03DF, 1500, 3 }, { 0x0AE8026E, 1500, 3 }, { 0x0B230275, 800, 2 } }, 0, { 0 } },
    { 76, 0x107902DB, 2, 2, 0, L"NATO - Leichter Panzer", 2, { { 0x10E00313, 600, 0 }, { 0x0B230275, 600, 2 } }, 3, { 0x0E0002CB, 0x1ABF03DF, 0x0AE8026E } },
    { 77, 0x2FBC05AB, 2, 2, 0, L"NATO - Transportwagen", 5, { { 0x10E00313, 750, 1 }, { 0x1ABF03DF, 1400, 3 }, { 0x0E0002CB, 1100, 2 }, { 0x0AE8026E, 1400, 3 }, { 0x0B230275, 750, 0 } }, 0, { 0 } },
    { 78, 0x2F3105E7, 2, 2, 0, L"NATO - Amphibientransporter", 5, { { 0x10E00313, 650, 1 }, { 0x1ABF03DF, 1300, 3 }, { 0x0E0002CB, 1000, 2 }, { 0x0AE8026E, 1300, 3 }, { 0x0B230275, 650, 2 } }, 0, { 0 } },
    { 79, 0x2077044D, 2, 2, 0, L"NATO - Schwere Artillerie", 2, { { 0x1ABF03DF, 1900, 0 }, { 0x0B230275, 1900, 0 } }, 3, { 0x0E0002CB, 0x10E00313, 0x0AE8026E } },
    { 80, 0x3D2506C7, 2, 1, 0, L"NATO - Mittelschwere Artillerie", 5, { { 0x0AE8026E, 1800, 3 }, { 0x1ABF03DF, 900, 1 }, { 0x10E00313, 1350, 2 }, { 0x0E0002CB, 1350, 2 }, { 0x0B230275, 900, 2 } }, 0, { 0 } },
    { 81, 0x3C1506AC, 2, 2, 0, L"NATO - Schweres Flak-Fahrzeug", 2, { { 0x1ABF03DF, 900, 0 }, { 0x0B230275, 900, 2 } }, 3, { 0x0E0002CB, 0x10E00313, 0x0AE8026E } },
    { 82, 0x235104C6, 2, 2, 0, L"NATO - Mittelschweres Flak-Fahrzeug", 5, { { 0x0AE8026E, 1300, 3 }, { 0x10E00313, 1300, 3 }, { 0x1ABF03DF, 650, 1 }, { 0x0E0002CB, 1100, 2 }, { 0x0B230275, 650, 2 } }, 0, { 0 } },
    { 83, 0x1EDC04BF, 2, 1, 0, L"NATO - Sprengpionier", 3, { { 0x1ABF03DF, 600, 1 }, { 0x0E0002CB, 800, 2 }, { 0x0B230275, 600, 2 } }, 2, { 0x10E00313, 0x0AE8026E } },
    { 84, 0x78C208BA, 2, 3, 0, L"NATO - Reparaturpanzer", 2, { { 0x1ABF03DF, 900, 0 }, { 0x0B230275, 900, 0 } }, 3, { 0x0E0002CB, 0x10E00313, 0x0AE8026E } },
    { 85, 0x23AC051F, 2, 2, 0, L"NATO - Truppentransporter", 5, { { 0x0E0002CB, 550, 1 }, { 0x10E00313, 900, 2 }, { 0x0AE8026E, 1100, 3 }, { 0x1ABF03DF, 550, 1 }, { 0x0B230275, 550, 2 } }, 0, { 0 } },
    { 86, 0x34630590, 2, 2, 0, L"NATO - Transport-LKW", 2, { { 0x0E0002CB, 300, 0 }, { 0x0B230275, 300, 2 } }, 3, { 0x10E00313, 0x0AE8026E, 0x1ABF03DF } },
    { 87, 0x1F3404D2, 2, 3, 0, L"NATO - Schwerer Kampfhubschrauber", 2, { { 0x0AE8026E, 1200, 0 }, { 0x0B230275, 1200, 0 } }, 3, { 0x0E0002CB, 0x1ABF03DF, 0x10E00313 } },
    { 88, 0x2E3A054D, 2, 3, 0, L"NATO - Mittelschwerer Kampfhubschrauber", 5, { { 0x0AE8026E, 900, 1 }, { 0x0E0002CB, 1400, 2 }, { 0x10E00313, 1800, 3 }, { 0x1ABF03DF, 1800, 3 }, { 0x0B230275, 900, 0 } }, 0, { 0 } },
    { 89, 0x374A0650, 2, 2, 0, L"NATO - Transporthubschrauber", 5, { { 0x0AE8026E, 650, 1 }, { 0x10E00313, 1300, 3 }, { 0x1ABF03DF, 1300, 3 }, { 0x0E0002CB, 1000, 2 }, { 0x0B230275, 650, 2 } }, 0, { 0 } },
    { 90, 0x290704A1, 2, 2, 0, L"NATO - Sp\u00E4hhubschrauber", 5, { { 0x0AE8026E, 600, 1 }, { 0x0E0002CB, 1000, 2 }, { 0x1ABF03DF, 1800, 3 }, { 0x10E00313, 1800, 3 }, { 0x0B230275, 600, 2 } }, 0, { 0 } },
    { 91, 0xA69E0B81, 0, 0, 0, L"NATO - MG-Befestigung", 0, { { 0 } }, 0, { 0 } },
    { 92, 0x908B0ABC, 0, 0, 0, L"NATO - Panzerabwehr-Befestigung", 0, { { 0 } }, 0, { 0 } },
    { 93, 0x85AA0A4A, 0, 0, 0, L"NATO - Flak-Befestigung", 0, { { 0 } }, 0, { 0 } },
    { 94, 0x16FB0409, 3, 0, 0, L"UdSSR - Gewehrsch\u00FCtze", 0, { { 0 } }, 0, { 0 } },
    { 95, 0x6E42091B, 3, 0, 0, L"UdSSR - Luftlande-Infanterie", 0, { { 0 } }, 0, { 0 } },
    { 96, 0x44950730, 3, 0, 0, L"UdSSR - MG-Sch\u00FCtze", 0, { { 0 } }, 0, { 0 } },
    { 97, 0x12CD038F, 3, 0, 0, L"UdSSR - Sanit\u00E4ter", 0, { { 0 } }, 0, { 0 } },
    { 98, 0x4C130785, 3, 0, 0, L"UdSSR - Sanit\u00E4ter", 0, { { 0 } }, 0, { 0 } },
    { 99, 0x1FE704C7, 3, 0, 0, L"UdSSR - Panzerabwehrsoldat", 0, { { 0 } }, 0, { 0 } },
    { 100, 0x2E1505D9, 3, 0, 0, L"UdSSR - Flak-Soldat", 0, { { 0 } }, 0, { 0 } },
    { 101, 0x54D80802, 3, 2, 5, L"UdSSR - Panzerabwehr-Infanterie", 3, { { 0x0E0002CB, 800, 0 }, { 0x0B230275, 800, 0 }, { 0x2DE50521, 800, 1 } }, 3, { 0x1ABF03DF, 0x10E00313, 0x0AE8026E } },
    { 102, 0x459D0755, 3, 2, 6, L"UdSSR - Infanterie", 6, { { 0x0E0002CB, 650, 1 }, { 0x1ABF03DF, 1000, 2 }, { 0x10E00313, 1300, 3 }, { 0x0AE8026E, 1300, 3 }, { 0x0B230275, 650, 0 }, { 0x2DE50521, 650, 1 } }, 0, { 0 } },
    { 103, 0x174C041E, 3, 1, 2, L"UdSSR - Scharfsch\u00FCtze", 3, { { 0x0E0002CB, 500, 0 }, { 0x0B230275, 500, 2 }, { 0x2DE50521, 500, 4 } }, 3, { 0x10E00313, 0x0AE8026E, 0x1ABF03DF } },
    { 104, 0x4569073C, 3, 0, 0, L"UdSSR - Luftlande-Infanterieeinheit", 0, { { 0 } }, 0, { 0 } },
    { 105, 0x0E5702BE, 3, 3, 0, L"UdSSR - Schwerer Panzer", 2, { { 0x10E00313, 1200, 0 }, { 0x0B230275, 1200, 0 } }, 3, { 0x0E0002CB, 0x1ABF03DF, 0x0AE8026E } },
    { 106, 0x0B970269, 3, 2, 0, L"UdSSR - Mittelschwerer Panzer", 5, { { 0x10E00313, 800, 1 }, { 0x0E0002CB, 1200, 2 }, { 0x1ABF03DF, 1500, 3 }, { 0x0AE8026E, 1500, 3 }, { 0x0B230275, 800, 2 } }, 0, { 0 } },
    { 107, 0x12B5037D, 3, 2, 0, L"UdSSR - Leichter Panzer", 2, { { 0x10E00313, 600, 0 }, { 0x0B230275, 600, 2 } }, 3, { 0x0E0002CB, 0x1ABF03DF, 0x0AE8026E } },
    { 108, 0x1296035E, 3, 1, 0, L"UdSSR - Transportwagen", 5, { { 0x10E00313, 750, 1 }, { 0x1ABF03DF, 1400, 3 }, { 0x0E0002CB, 1100, 2 }, { 0x0AE8026E, 1400, 3 }, { 0x0B230275, 750, 0 } }, 0, { 0 } },
    { 109, 0x1267033D, 3, 2, 0, L"UdSSR - Amphibientransporter", 5, { { 0x10E00313, 650, 1 }, { 0x1ABF03DF, 1300, 3 }, { 0x0E0002CB, 1000, 2 }, { 0x0AE8026E, 1300, 3 }, { 0x0B230275, 650, 2 } }, 0, { 0 } },
    { 110, 0x1D1F045E, 3, 2, 0, L"UdSSR - Schwere Artillerie", 2, { { 0x1ABF03DF, 1900, 0 }, { 0x0B230275, 1900, 0 } }, 3, { 0x0E0002CB, 0x10E00313, 0x0AE8026E } },
    { 111, 0x21B504B7, 3, 1, 0, L"UdSSR - Mittelschwere Artillerie", 5, { { 0x0AE8026E, 1800, 3 }, { 0x1ABF03DF, 900, 1 }, { 0x10E00313, 1350, 2 }, { 0x0E0002CB, 1350, 2 }, { 0x0B230275, 900, 2 } }, 0, { 0 } },
    { 112, 0x2B730569, 3, 2, 0, L"UdSSR - Schweres Flak-Fahrzeug", 2, { { 0x1ABF03DF, 900, 0 }, { 0x0B230275, 900, 2 } }, 3, { 0x0E0002CB, 0x10E00313, 0x0AE8026E } },
    { 113, 0x2981056A, 3, 2, 0, L"UdSSR - Mittelschweres Flak-Fahrzeug", 5, { { 0x0AE8026E, 1300, 3 }, { 0x10E00313, 1300, 3 }, { 0x1ABF03DF, 650, 1 }, { 0x0E0002CB, 1100, 2 }, { 0x0B230275, 650, 2 } }, 0, { 0 } },
    { 114, 0x202204DA, 3, 1, 0, L"UdSSR - Sprengpionier", 3, { { 0x1ABF03DF, 600, 1 }, { 0x0E0002CB, 800, 2 }, { 0x0B230275, 600, 2 } }, 2, { 0x10E00313, 0x0AE8026E } },
    { 115, 0x0E9D02C1, 3, 3, 0, L"UdSSR - Reparaturpanzer", 2, { { 0x1ABF03DF, 900, 0 }, { 0x0B230275, 900, 0 } }, 3, { 0x0E0002CB, 0x10E00313, 0x0AE8026E } },
    { 116, 0x14F00340, 3, 2, 0, L"UdSSR - Truppentransporter", 5, { { 0x0E0002CB, 550, 1 }, { 0x10E00313, 900, 2 }, { 0x0AE8026E, 1100, 3 }, { 0x1ABF03DF, 550, 1 }, { 0x0B230275, 550, 2 } }, 0, { 0 } },
    { 117, 0x239F0469, 3, 2, 0, L"UdSSR - Transport-LKW", 2, { { 0x0E0002CB, 300, 0 }, { 0x0B230275, 300, 2 } }, 3, { 0x10E00313, 0x0AE8026E, 0x1ABF03DF } },
    { 118, 0x18AA0391, 3, 3, 0, L"UdSSR - Schwerer Kampfhubschrauber", 2, { { 0x0AE8026E, 1200, 0 }, { 0x0B230275, 1200, 0 } }, 3, { 0x0E0002CB, 0x1ABF03DF, 0x10E00313 } },
    { 119, 0x274C051D, 3, 3, 0, L"UdSSR - Mittelschwerer Kampfhubschrauber", 5, { { 0x0AE8026E, 900, 1 }, { 0x0E0002CB, 1400, 2 }, { 0x10E00313, 1800, 3 }, { 0x1ABF03DF, 1800, 3 }, { 0x0B230275, 900, 0 } }, 0, { 0 } },
    { 120, 0x19F0041B, 3, 2, 0, L"UdSSR - Transporthubschrauber", 5, { { 0x0AE8026E, 650, 1 }, { 0x10E00313, 1300, 3 }, { 0x1ABF03DF, 1300, 3 }, { 0x0E0002CB, 1000, 2 }, { 0x0B230275, 650, 2 } }, 0, { 0 } },
    { 121, 0x36E00624, 3, 2, 0, L"UdSSR - Sp\u00E4hhubschrauber", 5, { { 0x0AE8026E, 600, 1 }, { 0x0E0002CB, 1000, 2 }, { 0x1ABF03DF, 1800, 3 }, { 0x10E00313, 1800, 3 }, { 0x0B230275, 600, 2 } }, 0, { 0 } },
    { 122, 0xA9940B9C, 0, 0, 0, L"UdSSR - MG-Befestigung", 0, { { 0 } }, 0, { 0 } },
    { 123, 0x934B0AD7, 0, 0, 0, L"UdSSR - Panzerabwehr-Befestigung", 0, { { 0 } }, 0, { 0 } },
    { 124, 0x884F0A65, 0, 0, 0, L"UdSSR - Flak-Befestigung", 0, { { 0 } }, 0, { 0 } },
    { 125, 0x67F40778, 0, 0, 0, L"------- Spezialeinheiten -------", 0, { { 0 } }, 0, { 0 } },
    { 126, 0x11AA039B, 0, 0, 0, L"NICHT BENUTZEN", 0, { { 0 } }, 0, { 0 } },
    { 127, 0x1FF804F1, 0, 0, 0, L"NICHT BENUTZEN", 0, { { 0 } }, 0, { 0 } },
    { 128, 0x3C0C06A2, 0, 0, 0, L"Neutral - Pickup", 0, { { 0 } }, 0, { 0 } },
    { 129, 0x647508DC, 0, 0, 0, L"Neutral - Eiswagen", 0, { { 0 } }, 0, { 0 } },
    { 130, 0x3D4506ED, 0, 0, 0, L"Neutral - Schulbus", 0, { { 0 } }, 0, { 0 } },
    { 131, 0x540207D2, 0, 0, 0, L"Neutral - Schulbus", 0, { { 0 } }, 0, { 0 } },
    { 132, 0x64DC08D0, 0, 0, 0, L"Neutral - Stadtbus", 0, { { 0 } }, 0, { 0 } },
    { 133, 0x818909D7, 0, 0, 0, L"Neutral - Stadtbus", 0, { { 0 } }, 0, { 0 } },
    { 134, 0x818A09D8, 0, 0, 0, L"Neutral - Stadtbus", 0, { { 0 } }, 0, { 0 } },
    { 135, 0x519C07D1, 0, 0, 0, L"Neutral - Feuerwehrwagen", 0, { { 0 } }, 0, { 0 } },
    { 136, 0x519807CA, 0, 0, 0, L"Neutral - Krankenwagen", 0, { { 0 } }, 0, { 0 } },
    { 137, 0x4BC207A4, 0, 0, 0, L"Neutral - Lieferwagen", 0, { { 0 } }, 0, { 0 } },
    { 138, 0x64E908AB, 0, 0, 0, L"Neutral - Lieferwagen", 0, { { 0 } }, 0, { 0 } },
    { 139, 0x5CFD088F, 0, 0, 0, L"Neutral - Milit\u00E4rlaster", 0, { { 0 } }, 0, { 0 } },
    { 140, 0x3CEE06D2, 0, 0, 0, L"Neutral - Tanklaster", 0, { { 0 } }, 0, { 0 } },
    { 141, 0x565407B8, 0, 0, 0, L"UdSSR - Gewehrsch\u00FCtze", 0, { { 0 } }, 0, { 0 } },
    { 142, 0x5E63081F, 0, 0, 0, L"UdSSR - Truppentransporter", 5, { { 0x0E0002CB, 550, 1 }, { 0x10E00313, 900, 2 }, { 0x0AE8026E, 1100, 3 }, { 0x1ABF03DF, 550, 1 }, { 0x0B230275, 550, 2 } }, 0, { 0 } },
    { 143, 0x2A940592, 0, 0, 0, L"Krankenwagen", 0, { { 0 } }, 0, { 0 } },
    { 144, 0x8B550997, 1, 2, 0, L"US - Truppentransporter", 5, { { 0x0E0002CB, 550, 1 }, { 0x10E00313, 900, 2 }, { 0x0AE8026E, 1100, 3 }, { 0x1ABF03DF, 550, 1 }, { 0x0B230275, 550, 2 } }, 0, { 0 } },
    { 145, 0x8D9409F7, 1, 0, 0, L"US - Gewehrsch\u00FCtze", 0, { { 0 } }, 0, { 0 } },
    { 146, 0x853709AE, 1, 0, 0, L"US - Sanit\u00E4ter", 0, { { 0 } }, 0, { 0 } },
    { 147, 0xA5D10AE6, 1, 0, 0, L"US - Panzerabwehr-Infanterie", 0, { { 0 } }, 0, { 0 } },
    { 148, 0x6FE608A9, 1, 2, 0, L"US - Infanterie", 5, { { 0x0E0002CB, 650, 1 }, { 0x1ABF03DF, 1000, 2 }, { 0x10E00313, 1300, 3 }, { 0x0AE8026E, 1300, 3 }, { 0x0B230275, 650, 0 } }, 0, { 0 } },
    { 149, 0x7A2D0973, 1, 2, 0, L"US - Transportwagen", 5, { { 0x10E00313, 750, 1 }, { 0x1ABF03DF, 1400, 3 }, { 0x0E0002CB, 1100, 2 }, { 0x0AE8026E, 1400, 3 }, { 0x0B230275, 750, 0 } }, 1, { 0x066F01C7 } },
    { 150, 0x3D2A0653, 1, 2, 0, L"US - Sp\u00E4hhubschrauber", 5, { { 0x0AE8026E, 600, 1 }, { 0x0E0002CB, 1000, 2 }, { 0x1ABF03DF, 1800, 3 }, { 0x10E00313, 1800, 3 }, { 0x0B230275, 600, 2 } }, 1, { 0x066F01C7 } },
    { 151, 0x13900325, 1, 2, 0, L"US - Schwere Artillerie", 2, { { 0x1ABF03DF, 1900, 0 }, { 0x0B230275, 1900, 0 } }, 4, { 0x0E0002CB, 0x10E00313, 0x0AE8026E, 0x066F01C7 } },
    { 152, 0x54D1070F, 2, 2, 0, L"NATO - Schwere Artillerie", 2, { { 0x1ABF03DF, 1900, 0 }, { 0x0B230275, 1900, 0 } }, 4, { 0x0E0002CB, 0x10E00313, 0x0AE8026E, 0x066F01C7 } },
    { 153, 0x1FE30EFE, 0, 0, 0, L"NATO - Luftlande-Infanterie", 0, { { 0 } }, 2, { 0x10E00313, 0x0E0002CB } },
    { 154, 0x624D089D, 2, 0, 0, L"NATO - Luftlande-Infanterie", 0, { { 0 } }, 0, { 0 } },
    { 155, 0xBBE50C22, 0, 0, 0, L"Eroberter Harpoon-Marine-Abwehr-Raketenwerfer", 0, { { 0 } }, 0, { 0 } },
    { 156, 0x3CF00663, 0, 0, 0, L"Marine-Abwehr-Raketenwerfer 4K51 Rubezh", 0, { { 0 } }, 0, { 0 } },
    { 157, 0x793F0966, 0, 0, 0, L"UdSSR - Transporthubschrauber", 0, { { 0 } }, 0, { 0 } },
    { 158, 0x06B40206, 0, 0, 0, L"UdSSR - VIP-Fahrzeug", 0, { { 0 } }, 0, { 0 } },
    { 159, 0x8727096C, 0, 3, 0, L"Eroberter schwerer US-Panzer", 2, { { 0x10E00313, 1200, 0 }, { 0x0B230275, 1200, 0 } }, 4, { 0x0E0002CB, 0x1ABF03DF, 0x0AE8026E, 0x066F01C7 } },
    { 160, 0x622A07EF, 0, 2, 0, L"Eroberter leichter US-Panzer", 2, { { 0x10E00313, 600, 0 }, { 0x0B230275, 600, 2 } }, 4, { 0x0E0002CB, 0x1ABF03DF, 0x0AE8026E, 0x066F01C7 } },
    { 161, 0x79EC08B7, 0, 2, 0, L"Eroberter US-Transportwagen", 5, { { 0x10E00313, 750, 1 }, { 0x1ABF03DF, 1400, 3 }, { 0x0E0002CB, 1100, 2 }, { 0x0AE8026E, 1400, 3 }, { 0x0B230275, 750, 0 } }, 1, { 0x066F01C7 } },
    { 162, 0x4D660692, 0, 2, 0, L"Eroberter US-Amphibientransporter", 5, { { 0x10E00313, 650, 1 }, { 0x1ABF03DF, 1300, 3 }, { 0x0E0002CB, 1000, 2 }, { 0x0AE8026E, 1300, 3 }, { 0x0B230275, 650, 2 } }, 1, { 0x066F01C7 } },
    { 163, 0x39DA05A7, 0, 2, 0, L"Eroberte schwere US-Artillerie", 2, { { 0x1ABF03DF, 1900, 0 }, { 0x0B230275, 1900, 0 } }, 4, { 0x0E0002CB, 0x10E00313, 0x0AE8026E, 0x066F01C7 } },
    { 164, 0x39E105A8, 0, 2, 0, L"Erobertes mittelschweres US-Flak-Fahrzeug", 5, { { 0x0AE8026E, 1300, 3 }, { 0x10E00313, 1300, 3 }, { 0x1ABF03DF, 650, 1 }, { 0x0E0002CB, 1100, 2 }, { 0x0B230275, 650, 2 } }, 1, { 0x066F01C7 } },
    { 165, 0x588006FC, 0, 2, 0, L"Erobertes schweres US-Flak-Fahrzeug", 2, { { 0x1ABF03DF, 900, 0 }, { 0x0B230275, 900, 2 } }, 4, { 0x066F01C7, 0x0E0002CB, 0x10E00313, 0x0AE8026E } },
    { 166, 0x72B0087A, 0, 2, 0, L"Eroberte mittelschwere US-Artillerie", 5, { { 0x0AE8026E, 1800, 3 }, { 0x1ABF03DF, 900, 1 }, { 0x10E00313, 1350, 2 }, { 0x0E0002CB, 1350, 2 }, { 0x0B230275, 900, 2 } }, 1, { 0x066F01C7 } },
    { 167, 0x49F4068C, 0, 2, 0, L"Eroberter US-Truppentransporter", 5, { { 0x0E0002CB, 550, 1 }, { 0x10E00313, 900, 2 }, { 0x0AE8026E, 1100, 3 }, { 0x1ABF03DF, 550, 1 }, { 0x0B230275, 550, 2 } }, 1, { 0x066F01C7 } },
    { 168, 0x6FD00848, 0, 2, 0, L"Eroberter US-Transport-LKW", 2, { { 0x0E0002CB, 300, 0 }, { 0x0B230275, 300, 2 } }, 4, { 0x10E00313, 0x0AE8026E, 0x1ABF03DF, 0x066F01C7 } },
    { 169, 0x64C207EB, 0, 3, 0, L"Eroberter schwerer US-Kampfhubschrauber", 2, { { 0x0AE8026E, 1200, 0 }, { 0x0B230275, 1200, 0 } }, 4, { 0x0E0002CB, 0x1ABF03DF, 0x10E00313, 0x066F01C7 } },
    { 170, 0x48F60677, 0, 3, 0, L"Eroberter schwerer UdSSR-Panzer", 2, { { 0x10E00313, 1200, 0 }, { 0x0B230275, 1200, 0 } }, 4, { 0x0E0002CB, 0x1ABF03DF, 0x0AE8026E, 0x066F01C7 } },
    { 171, 0x42370622, 0, 2, 0, L"Eroberter mittelschwerer UdSSR-Panzer", 5, { { 0x10E00313, 800, 1 }, { 0x0E0002CB, 1200, 2 }, { 0x1ABF03DF, 1500, 3 }, { 0x0AE8026E, 1500, 3 }, { 0x0B230275, 800, 2 } }, 1, { 0x066F01C7 } },
    { 172, 0x550D0736, 0, 2, 0, L"Eroberter leichter UdSSR-Panzer", 2, { { 0x10E00313, 600, 0 }, { 0x0B230275, 600, 2 } }, 4, { 0x0E0002CB, 0x1ABF03DF, 0x0AE8026E, 0x066F01C7 } },
    { 173, 0x53D70717, 0, 1, 0, L"Eroberter UdSSR-Transportwagen", 5, { { 0x10E00313, 750, 1 }, { 0x1ABF03DF, 1400, 3 }, { 0x0E0002CB, 1100, 2 }, { 0x0AE8026E, 1400, 3 }, { 0x0B230275, 750, 0 } }, 1, { 0x066F01C7 } },
    { 174, 0x6A660817, 0, 2, 0, L"Eroberte schwere UdSSR-Artillerie", 2, { { 0x1ABF03DF, 1900, 0 }, { 0x0B230275, 1900, 0 } }, 4, { 0x0E0002CB, 0x10E00313, 0x0AE8026E, 0x066F01C7 } },
    { 175, 0x408106A8, 1, 0, 0, L"US - Transporthubschrauber", 0, { { 0 } }, 0, { 0 } },
    { 176, 0x3380058E, 0, 0, 0, L"US - Mittelschwerer Kampfhubschrauber", 0, { { 0 } }, 0, { 0 } },
    { 177, 0x337F058B, 0, 0, 0, L"US - Mittelschwerer Kampfhubschrauber", 0, { { 0 } }, 0, { 0 } },
    { 178, 0x417F067F, 0, 0, 0, L"UdSSR - Sp\u00E4hhubschrauber", 0, { { 0 } }, 0, { 0 } },
    { 179, 0x481C06A9, 0, 0, 0, L"UdSSR - Sp\u00E4hhubschrauber", 0, { { 0 } }, 0, { 0 } },
    { 180, 0x4EA30774, 0, 0, 0, L"US - Sprengpionier", 0, { { 0 } }, 0, { 0 } },
    { 181, 0x21670460, 1, 2, 0, L"US - Truppentransporter", 5, { { 0x0E0002CB, 550, 1 }, { 0x10E00313, 900, 2 }, { 0x0AE8026E, 1100, 3 }, { 0x1ABF03DF, 550, 1 }, { 0x0B230275, 550, 2 } }, 0, { 0 } },
    { 182, 0x87320927, 3, 2, 0, L"UdSSR - Schwere Artillerie", 2, { { 0x1ABF03DF, 1900, 0 }, { 0x0B230275, 1900, 0 } }, 3, { 0x0E0002CB, 0x10E00313, 0x0AE8026E } },
    { 183, 0x4CE4078B, 1, 3, 0, L"US - Panzer-Ass", 2, { { 0x10E00313, 1200, 0 }, { 0x0B230275, 1200, 0 } }, 3, { 0x0E0002CB, 0x1ABF03DF, 0x0AE8026E } },
    { 184, 0x66CB07CA, 1, 2, 0, L"US - Sp\u00E4hhubschrauber", 5, { { 0x0AE8026E, 600, 1 }, { 0x0E0002CB, 1000, 2 }, { 0x1ABF03DF, 1800, 3 }, { 0x10E00313, 1800, 3 }, { 0x0B230275, 600, 2 } }, 0, { 0 } },
    { 185, 0x3D3505FF, 1, 2, 0, L"US - Truppentransporter", 5, { { 0x0E0002CB, 550, 1 }, { 0x10E00313, 900, 2 }, { 0x0AE8026E, 1100, 3 }, { 0x1ABF03DF, 550, 1 }, { 0x0B230275, 550, 2 } }, 0, { 0 } },
    { 186, 0x2D0605B7, 3, 2, 0, L"Su-25 Frogfoot", 5, { { 0x0AE8026E, 600, 1 }, { 0x0E0002CB, 1000, 2 }, { 0x1ABF03DF, 1800, 3 }, { 0x10E00313, 1800, 3 }, { 0x0B230275, 600, 2 } }, 0, { 0 } },
    { 187, 0x688908D7, 3, 2, 0, L"Su-25 Frogfoot", 5, { { 0x0AE8026E, 600, 1 }, { 0x0E0002CB, 1000, 2 }, { 0x1ABF03DF, 1800, 3 }, { 0x10E00313, 1800, 3 }, { 0x0B230275, 600, 2 } }, 0, { 0 } },
    { 188, 0xB7450B85, 3, 0, 0, L"UdSSR - Spetsnaz", 0, { { 0 } }, 0, { 0 } },
    { 189, 0x36D30629, 1, 2, 0, L"US - Schwere Artillerie", 2, { { 0x1ABF03DF, 1900, 0 }, { 0x0B230275, 1900, 0 } }, 3, { 0x0E0002CB, 0x10E00313, 0x0AE8026E } },
    { 190, 0x52ED0778, 1, 2, 0, L"US - Schweres Flak-Fahrzeug", 2, { { 0x1ABF03DF, 900, 0 }, { 0x0B230275, 900, 2 } }, 3, { 0x0E0002CB, 0x10E00313, 0x0AE8026E } },
    { 191, 0x9E570AE1, 2, 2, 0, L"NATO - Schweres Flak-Fahrzeug", 2, { { 0x1ABF03DF, 900, 0 }, { 0x0B230275, 900, 2 } }, 3, { 0x0E0002CB, 0x10E00313, 0x0AE8026E } },
    { 192, 0x25520538, 1, 0, 0, L"US - Gewehrsch\u00FCtze", 0, { { 0 } }, 0, { 0 } },
};
#define NROW ((int)(sizeof(k_rows) / sizeof(k_rows[0])))
#define NT_MAX 210
#define SPR 0x2DE50521
static const DWORD k_tabRole[4] = { ROLE_ARMY, ROLE_ENGINEER, ROLE_ARMOR, ROLE_AIR };
static const char *const k_tabKey[4] = { "InGame_Tab_Infantry", "InGame_Tab_Support", "InGame_Tab_Armor", "InGame_Tab_Air" };

/* fake memory */
/* Linked at /BASE:0x300000 (no ASLR) */
static BYTE g_space[0xC00000];
static const DWORD k_codePages[] = { 0x008D6000, 0x00939000, 0x00962000, 0x00984000, 0x009AA000, 0x009B7000, 0x009B9000 };
#define W32(a, v) (*(volatile DWORD *)(DWORD)(a) = (DWORD)(v))
#define B8(a) (*(volatile BYTE *)(DWORD)(a))
static BYTE *f_type, *f_node, *f_reg, *f_rm, *f_roles, *f_ui, *f_rh, *f_wb, *f_wt, *f_p;
static DWORD *f_cost, *f_black;
static int s_present[NT_MAX], s_nPresent;
static wchar_t s_extraName[NT_MAX][32];
#define TYPE(i) ((DWORD)(f_type + (i) * 0x270))
#define COSTS(i) ((DWORD)(f_cost + (i) * 30))
static int s_btnCalls, s_btnLast, s_refreshCalls, s_allowCalls, s_setCost;
#define P ((DWORD)f_p)
#define RH ((DWORD)f_rh)

static int TypeIndex(DWORD t) { return (int)((t - (DWORD)f_type) / 0x270); }

/* 0x9622B0 stand-in: update or append the SP-role entry */
static void __cdecl SetCostC(DWORD t, int cost, int kind)
{
    int i = TypeIndex(t), n = (int)RD(t + 0x180), j;
    DWORD c = COSTS(i);
    s_setCost++;
    for (j = 0; j < n; j++)
        if (RD(c + j * 12) == SPR) {
            W32(c + j * 12 + 4, cost);
            W32(c + j * 12 + 8, kind);
            return;
        }
    if (n < 10) {
        W32(c + n * 12, SPR);
        W32(c + n * 12 + 4, cost);
        W32(c + n * 12 + 8, kind);
        W32(t + 0x180, n + 1);
    }
}
static __declspec(naked) void T_SetSpCost(void)
{
    __asm {
        push ecx
        push edx
        push dword ptr [esp + 16]
        push dword ptr [esp + 16]
        push eax
        call SetCostC
        add esp, 12
        pop edx
        pop ecx
        ret 8
    }
}
static DWORD s_disallow;
static int __cdecl AllowedC(DWORD hash)
{
    s_allowCalls++;
    return hash != s_disallow;
}
static __declspec(naked) void T_Allowed(void)
{
    __asm {
        push ecx
        push edx
        push dword ptr [esp + 16]
        call AllowedC
        add esp, 4
        pop edx
        pop ecx
        ret 8
    }
}
static __declspec(naked) void T_Loc(void)
{
    __asm {
        mov eax, 77
        ret
    }
}
static __declspec(naked) void T_SetState(void)
{
    __asm {
        mov eax, dword ptr [esp + 4]
        mov dword ptr [ecx + 0xE8], eax
        ret 4
    }
}
static void __stdcall T_BtnList(DWORD rh, int tab)
{
    int i;
    s_btnCalls++;
    s_btnLast = tab;
    W32(rh + 0x24, tab);
    for (i = 0; i < 4; i++)
        B8(RD(rh + 0x50 + i * 4) + 0x14C) = (BYTE)(i == tab);
}
static void __fastcall T_Refresh(DWORD p, DWORD edx)
{
    (void)edx;
    s_refreshCalls++;
    W32(RD(p + 0x11070) + 0x24, 5);   /* refresh 0x8D7640 */
}
static void Jmp(DWORD va, void *to)
{
    B8(va) = 0xE9;
    W32(va + 1, (DWORD)to - va - 5);
}

static int MapRegions(void)
{
    DWORD lo = (DWORD)g_space, hi = lo + sizeof(g_space), old;
    int i;
    BYTE *heap;
    if (lo > 0x00401000 || hi < 0x00EA0000) {
        printf("  fake memory at %08lX-%08lX does not cover 0x401000-0xEA0000 (exe not at 0x300000?)\n", lo, hi);
        return 0;
    }
    for (i = 0; i < (int)(sizeof(k_codePages) / sizeof(k_codePages[0])); i++)
        if (!VirtualProtect((void *)k_codePages[i], 0x1000, PAGE_EXECUTE_READWRITE, &old)) {
            printf("  cannot make 0x%08lX executable (error %lu)\n", k_codePages[i], GetLastError());
            return 0;
        }
    heap = (BYTE *)VirtualAlloc(NULL, 0x100000, MEM_COMMIT, PAGE_READWRITE);
    if (!heap)
        return 0;
    f_type = heap;                        /* NT_MAX * 0x270 = 0x20000 */
    f_cost = (DWORD *)(heap + 0x20000);
    f_black = (DWORD *)(heap + 0x28000);
    f_node = heap + 0x2A000;              /* NT_MAX * 0x10 */
    f_reg = heap + 0x2C000;
    f_rm = heap + 0x2C100;
    f_roles = heap + 0x2D000;             /* 7 * 0x410 */
    f_ui = heap + 0x30000;
    f_rh = heap + 0x31000;
    f_wb = heap + 0x32000;                /* 4 * 0x200 */
    f_wt = heap + 0x33000;
    f_p = heap + 0x40000;                 /* 0x12000 */
    Jmp(FN_BTNLIST, (void *)T_BtnList);
    Jmp(FN_MENUREFRESH, (void *)T_Refresh);
    Jmp(FN_SETSPCOST, (void *)T_SetSpCost);
    Jmp(FN_ALLOWED, (void *)T_Allowed);
    Jmp(FN_LOCINDEX, (void *)T_Loc);
    Jmp(FN_STATE_BTN, (void *)T_SetState);
    Jmp(FN_STATE_TXT, (void *)T_SetState);
    W32(VT_WBTN + 0x20, FN_STATE_BTN);
    W32(VT_WTXT + 0x20, FN_STATE_TXT);
    return 1;
}

/* one fake unit type at slot i */
static void PutType(int i, int id, DWORD hash, int team, int occ, int left, const wchar_t *name,
                    int nc, const TCost *c, int nb, const DWORD *b)
{
    DWORD t = TYPE(i);
    int j;
    memset((void *)t, 0, 0x270);
    W32(t + 0x14, id);
    W32(t + 0x4C, hash);
    W32(t + 0xC0, team);
    W32(t + 0xF4, occ);
    W32(t + 0x170, nb);
    W32(t + 0x17C, (DWORD)(f_black + i * 8));
    for (j = 0; j < nb; j++)
        f_black[i * 8 + j] = b[j];
    W32(t + 0x180, nc);
    W32(t + 0x18C, COSTS(i));
    for (j = 0; j < nc; j++) {
        W32(COSTS(i) + j * 12, c[j].role);
        W32(COSTS(i) + j * 12 + 4, c[j].cost);
        W32(COSTS(i) + j * 12 + 8, c[j].kind);
    }
    W32(t + 0x23C, id - 1);
    W32(t + 0x240, (DWORD)name);
    W32(t + 0x260, left);
}

static int s_nodeN;
static DWORD Build(int *idx, int n)
{
    DWORD node;
    int m = n / 2;
    if (n <= 0)
        return 0;
    node = (DWORD)(f_node + (s_nodeN++) * 0x10);
    W32(node, TYPE(idx[m]));
    W32(node + 4, RD(TYPE(idx[m]) + 0x4C));
    W32(node + 8, Build(idx, m));
    W32(node + 0xC, Build(idx + m + 1, n - m - 1));
    return node;
}
static int CmpKey(const void *a, const void *b)
{
    int x = RDI(TYPE(*(const int *)a) + 0x4C), y = RDI(TYPE(*(const int *)b) + 0x4C);
    return x < y ? -1 : x > y;
}
static void Tree(void)
{
    int idx[NT_MAX];
    memcpy(idx, s_present, s_nPresent * sizeof(int));
    qsort(idx, s_nPresent, sizeof(int), CmpKey);
    s_nodeN = 0;
    W32(f_reg + 8, Build(idx, s_nPresent));
}
static void Present(int i, int on)
{
    int j;
    for (j = 0; j < s_nPresent && s_present[j] != i; j++)
        ;
    if (on && j == s_nPresent)
        s_present[s_nPresent++] = i;
    else if (!on && j < s_nPresent)
        s_present[j] = s_present[--s_nPresent];
    Tree();
}

/* a new mission of `team` */
static void World(int team)
{
    int i;
    s_nPresent = 0;
    for (i = 0; i < NROW; i++) {
        const TRow *r = &k_rows[i];
        PutType(i, r->id, r->hash, r->team, r->occ, r->left, r->name, r->nc, r->c, r->nb, r->b);
        s_present[s_nPresent++] = i;
    }
    Tree();
    W32(f_reg, (DWORD)f_reg + 0x80);      /* mission (only passed to 0x9847C0) */
    W32(G_TYPEREG, (DWORD)f_reg);
    for (i = 0; i < 7; i++) {
        DWORD role = (DWORD)(f_roles + i * 0x410);
        W32(role + 0x404, i < 4 ? k_tabRole[i] : i == 4 ? 0x0B230275 : i == 5 ? SPR : 0x4CAA06CD);
        W32(role + 0x408, i < 4 ? (DWORD)k_tabKey[i] : 0);
        W32(f_rm + 0x400 + i * 4, role);
    }
    W32(f_rm + 0x48, (DWORD)f_rm + 0x400);
    W32(f_rm + 0x6C, 4);
    W32(f_rm + 0x70, 7);
    W32(G_ROLES, (DWORD)f_rm);
    W32(f_ui + 0x2C, team);
    W32(G_UI, (DWORD)f_ui);
    W32(G_SPROLE, SPR);
    W32(G_LOCTAB, (DWORD)f_ui + 0x800);
    memset(f_rh, 0, 0x300);
    W32(RH, VT_RH);
    W32(RH + 0x20, SPR);
    W32(RH + 0x24, 5);
    for (i = 0; i < 4; i++) {
        DWORD b = (DWORD)(f_wb + i * 0x200), t = (DWORD)(f_wt + i * 0x200);
        memset((void *)b, 0, 0x200);
        memset((void *)t, 0, 0x200);
        W32(b, VT_WBTN);
        W32(b + 0xE8, 2);
        W32(t, VT_WTXT);
        W32(t + 0xE8, 2);
        W32(RH + 0x50 + i * 4, b);
        W32(RH + 0x78 + i * 4, t);
    }
    memset(f_p, 0, 0x12000);
    W32(P, VT_EXP_PLAYER);
    W32(P + 0x11070, RH);
}

static void Open(void)
{
    int i;
    W32(RH + 0x24, 5);
    for (i = 0; i < 4; i++) {
        W32(RD(RH + 0x50 + i * 4) + 0xE8, 2);
        W32(RD(RH + 0x78 + i * 4) + 0xE8, 2);
    }
}
static void Tick(void) { All_Tick(0, P); }
static void Periodic(void)
{
    g_allTicks = ALL_SCAN_TICKS - 1;
    Tick();
}
static int Row(int id)
{
    int i;
    for (i = 0; i < NROW; i++)
        if (k_rows[i].id == id)
            return i;
    return -1;
}
static int Shown(void)   /* 1 = all 4 tab buttons and texts shown */
{
    int i, ok = 1;
    for (i = 0; i < 4; i++)
        ok &= RDI(RD(RH + 0x50 + i * 4) + 0xE8) == 0 && RDI(RD(RH + 0x78 + i * 4) + 0xE8) == 0;
    return ok;
}
static const char *Lists(void)
{
    static char b[64];
    _snprintf(b, sizeof(b) - 1, "%d/%d/%d/%d/%d", s_sum.list[0], s_sum.list[1], s_sum.list[2], s_sum.list[3], s_sum.list[ALL_SP]);
    return b;
}
static int Logged(const char *s) { return strstr(s_log, s) != NULL; }

int main(void)
{
    static const TCost spOnly = { SPR, 100, 1 };
    static const struct { int id, cost; } later[5] = { { 14, 800 }, { 15, 600 }, { 16, 750 }, { 23, 900 }, { 24, 500 } };
    int i, b0, a0;

    if (!MapRegions()) {
        printf("RESULT alltest skipped: fake memory not available (exp - only if this line shows)\n");
        return 0;
    }
    g_cheatActive = 1;
    g_allState = 1;
    g_allRefreshOk = 1;
    g_allBtnOk = 1;
    g_limOn = 1;                          /* the player's setup */
    g_limListOk = 1;
    g_limState = 1;
    g_allTicks = ALL_SCAN_TICKS;

    /* A: usfarmland5 */
    World(3);
    All_Set(1);
    Tick();
    printf("RESULT USSR on: set %d chosen %d new %d mission %d lists %s unreach %d (exp 20 17 17 3 6/7/5/4/3 0)\n",
           s_sum.nSet, s_sum.nChosen, s_sum.added, s_sum.nOff, Lists(), s_sum.unreach);
    printf("RESULT USSR left out: special %d '%s' captured %d other %d noRoom %d variants %d disallowed %d cap %d"
           " (exp 1 'Su-25 Frogfoot' 16 53 17 22 0 0)\n", s_sum.special, s_sum.specialNames, s_sum.neutral, s_sum.other,
           s_sum.noRoom, s_sum.variant, s_sum.disallowed, s_sum.cap);
    printf("RESULT USSR panel: refresh %d btnlist %d tab %d RH+0x24 %d tabs shown %d logs %d%d (exp 1 1 2 2 1 11)\n",
           s_refreshCalls, s_btnCalls, s_btnLast, RDI(RH + 0x24), Shown(),
           Logged("  left out: 1 scripted special (Su-25 Frogfoot)"), Logged("opens on the Armor tab"));

    Tick();
    a0 = s_setCost;
    Open();
    Tick();
    printf("RESULT reopen: tab %d btnlist %d shown %d new prices %d (exp 2 2 1 0)\n", RDI(RH + 0x24), s_btnCalls, Shown(),
           s_setCost - a0);

    W32(RH + 0x24, 0);
    Tick();
    Open();
    Tick();
    printf("RESULT last tab kept: tab %d last %d btnlist %d (exp 0 0 3)\n", RDI(RH + 0x24), g_allLastTab, s_btnCalls);

    for (i = 0; i < 5; i++)
        SetCostC(TYPE(Row(later[i].id)), later[i].cost, 1);
    W32(RH + 0x24, 5);
    a0 = s_setCost;
    Tick();
    printf("RESULT mission adds 5: set %d chosen %d mission %d new %d lists %s tab %d btnlist %d (exp 20 12 8 0 6/7/5/4/8 0 4)\n",
           s_sum.nSet, s_sum.nChosen, s_sum.nOff, s_setCost - a0, Lists(), RDI(RH + 0x24), s_btnCalls);

    lstrcpyW(s_extraName[199], L"Test no tab");
    PutType(199, 199, 0x7EFFFFFF, 3, 1, 0, s_extraName[199], 1, &spOnly, 4, k_tabRole);
    Present(199, 1);
    W32(RH + 0x24, 5);
    Tick();
    a0 = s_allowCalls;
    b0 = s_btnCalls;
    Tick();
    printf("RESULT unreachable unit: unreach %d lists %s tab %d btnlist %d hold %d next tick scans %d logged %d"
           " (exp 1 6/7/5/4/9 5 4 1 0 1)\n", s_sum.unreach, Lists(), RDI(RH + 0x24), b0, g_allHold, s_allowCalls - a0,
           Logged("1 mission units only in the mission list"));

    W32(TYPE(199) + 0x180, 0);
    Periodic();
    Tick();
    printf("RESULT unit gone, panel open: unreach %d tab %d btnlist %d hold %d", s_sum.unreach, RDI(RH + 0x24),
           s_btnCalls, g_allHold);
    Open();
    Tick();
    printf(", reopened: tab %d btnlist %d hold %d (exp 0 5 4 1, 0 5 0)\n", RDI(RH + 0x24), s_btnCalls, g_allHold);
    Present(199, 0);

    /* G: 6 SP-only mission units */
    for (i = 0; i < 6; i++) {
        wsprintfW(s_extraName[192 + i], L"Test SP-only %d", i);
        PutType(192 + i, 200 + i, 0x7F000000 + i, 3, 1, 0, s_extraName[192 + i], 1, &spOnly, 0, NULL);
        Present(192 + i, 1);
    }
    Periodic();
    printf("RESULT 6 SP-only units: mission %d lists %s unreach %d tab %d logged %d (exp 14 12/13/11/10/14 0 0 1)\n",
           s_sum.nOff, Lists(), s_sum.unreach, RDI(RH + 0x24), Logged("Support: only the first 10 by type order"));
    for (i = 0; i < 6; i++)
        Present(192 + i, 0);

    g_limOn = 0;
    W32(TYPE(Row(103)) + 0x260, 0);
    Periodic();
    printf("RESULT limits off, sniper 0 left: lists %s unreach %d (exp 6/7/5/4/7 0)\n", Lists(), s_sum.unreach);
    g_limOn = 1;
    W32(TYPE(Row(103)) + 0x260, 2);
    Periodic();

    g_allAutoN = 0;
    g_allAutoWin = 0;
    b0 = s_btnCalls;
    for (i = 0; i < 20; i++) {
        W32(RH + 0x24, 5);
        Tick();
    }
    printf("RESULT list reset every tick: switches %d off %d tab %d logged %d (exp 8 1 5 1)\n", s_btnCalls - b0,
           g_allAutoOff, RDI(RH + 0x24), Logged("keeps going back to the mission list"));
    g_allAutoOff = 0;

    W32(RH + 0x24, 2);
    Tick();
    b0 = s_btnCalls;
    a0 = s_refreshCalls;
    All_Set(0);
    Tick();
    printf("RESULT off: N %ld tab %d tab state %d btnlist +%d refresh +%d (exp 0 5 2 1 1)\n", g_allN, RDI(RH + 0x24),
           RDI(RD(RH + 0x50) + 0xE8), s_btnCalls - b0, s_refreshCalls - a0);

    /* K: a US mission */
    All_Reset();
    World(1);
    All_Set(1);
    Tick();
    printf("RESULT US on: set %d chosen %d new %d lists %s special %d '%s' other %d tab %d (exp 20 20 20 5/7/5/4/0 1 'US - Panzer-Ass' 66 2)\n",
           s_sum.nSet, s_sum.nChosen, s_sum.added, Lists(), s_sum.special, s_sum.specialNames, s_sum.other, RDI(RH + 0x24));

    All_Reset();
    World(2);
    a0 = s_refreshCalls;
    Tick();
    printf("RESULT NATO start: set %d chosen %d lists %s special %d tab %d refresh +%d (exp 20 20 5/7/5/4/0 0 2 0)\n",
           s_sum.nSet, s_sum.nChosen, Lists(), s_sum.special, RDI(RH + 0x24), s_refreshCalls - a0);

    /* M: never in a multiplayer match */
    B8(P + 0x11418) = 1;
    W32(RH + 0x24, 5);
    b0 = s_btnCalls;
    Tick();
    Periodic();
    printf("RESULT multiplayer flag: btnlist +%d tab %d (exp 0 5)\n", s_btnCalls - b0, RDI(RH + 0x24));

    All_Reset();
    World(1);
    for (i = b0 = 0; i < NROW && b0 < 3; i++)
        if (k_rows[i].team == 1 && k_rows[i].occ && k_rows[i].nc > 2) {
            SetCostC(TYPE(i), 500 + i, 1);
            b0++;
        }
    g_allOn = 1;
    Tick();
    printf("RESULT the host's entries: set %d (exp 20)\n", s_sum.nSet);
    All_Reset();
    W32(RH + 0x24, 5);
    Open();
    g_cheatActive = 0;
    g_allOn = 1;
    a0 = s_refreshCalls; b0 = s_setCost;
    Units_MateTick(P);
    printf("RESULT partner before the list: refresh +%d N %ld (exp 0 0)\n", s_refreshCalls - a0, g_allN);
    Units_MateSet(P, 0, 2);
    Units_MateTick(P);
    printf("RESULT partner, the mission's list: refresh +%d N %ld tabs shown %d (exp 1 0 0)\n", s_refreshCalls - a0, g_allN, Shown());
    Units_MateSet(P, 0, 0);
    printf("RESULT partner, only a number changed: refresh +%d (exp 1)\n", s_refreshCalls - a0);
    Units_MateSet(P, 1, 3);
    Units_MateTick(P);
    printf("RESULT partner, all types: refresh +%d set %d new prices %d tabs shown %d tab %d (exp 2 20 0 1 2)\n",
           s_refreshCalls - a0, s_sum.nSet, s_setCost - b0, Shown(), RDI(RH + 0x24));
    W32(RH + 0x24, 0);
    Units_MateTick(P);
    Open();
    Units_MateTick(P);
    printf("RESULT partner opens it again: tab %d tabs shown %d refresh +%d (exp 0 1 2)\n", RDI(RH + 0x24), Shown(), s_refreshCalls - a0);
    Units_MateSet(P, 0, 0);
    Units_MateTick(P);
    printf("RESULT partner, the host switches it off: refresh +%d N %ld tabs shown %d (exp 3 0 0)\n", s_refreshCalls - a0, g_allN, Shown());
    Units_MateSet(P, 1, 0);
    Units_MateEnd();
    Units_MateTick(P);
    printf("RESULT partner, over: refresh +%d N %ld mate %d (exp 3 0 0)\n", s_refreshCalls - a0, g_allN, g_allMate);
    g_cheatActive = 1;
    World(1);
    Tick();
    printf("RESULT own cheat again afterwards: set %d (exp 20)\n", s_sum.nSet);
    return 0;
}
