// WicFix setup: install, uninstall, check
using System;
using System.Collections;
using System.Collections.Generic;
using System.Collections.Specialized;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Management;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Security.Principal;
using System.Text;
using System.Text.RegularExpressions;
using System.Web.Script.Serialization;
using Microsoft.Win32;

enum Kind { Text, Ok, Info, Warn, Fail, Head }

// questions of the setup, the window answers them with its switches
enum Q { Folder, Variant, Foreign, ReplaceNewer, Laa, GpuChange, GpuSet, Layers, NoState, KeepIni }

interface IFront
{
    void Say(Kind kind, string text);
    bool Ask(Q id, string question, bool preset);
    string AskPath(string question);
}

class Abort : Exception { public Abort(string m) : base(m) { } }

class ExeInfo
{
    public string Md5, Norm = "", Kind = "unsupported";
    public bool Laa, Header;
    public uint Stamp, Ep, Soi;
}

class DllInfo
{
    public bool Exists, IsWicFix;
    public string Product = "", Version = "", Md5 = "";
    public Version Ver;
}

class DocMove { public string From, To; }

class State
{
    readonly OrderedDictionary d = new OrderedDictionary(StringComparer.OrdinalIgnoreCase);
    public State() { d["date"] = ""; d["setupVersion"] = ""; }
    public string this[string k]
    {
        get { return d.Contains(k) ? (string)d[k] : ""; }
        set { d[k] = value ?? ""; }
    }
    public bool Has(string k) { return this[k] != ""; }
    public void Remove(string k) { d.Remove(k); }
    public IEnumerable<string> Keys { get { return d.Keys.Cast<string>().ToList(); } }
}

class Plan { public bool Laa, ReplaceNewer, KeepIni = true; }

class Engine
{
    public const string Ver = "2.3.4";
    const string GogId = "1438332414";
    const string Md5Gog = "bf7ed37ac029cc3dc503df13e4a83d99";      // GOG 1.0.1.1 (b35)
    const string Md5GogLaa = "7a5b95b052e794429760f55321577a27";   // with the 4 GB flag
    const string Md5GogNorm = "4ebdab7ffc71b6afb6bd578a6af69151";  // flag and checksum cleared
    const string BuildString = "henrik.davidsson/MSV-BUILD-04 at 10:51:42 on Jun 10 2009.";
    const string GpuKey = @"Software\Microsoft\DirectX\UserGpuPreferences";
    const string LayersKey = @"Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers";
    const string OldLogsRx = @"^(wicfix2?|wicdebug2?|WicFix-(Report|Bericht))_\d{4}-\d\d-\d\d_\d\d-\d\d-\d\d(_[2-9])?\.(log|txt)$";
    static readonly string[] LogNames = { "wicfix.log", "wicdebug.log", "wicfix2.log", "wicdebug2.log" };
    static readonly string[] LogDirs = { "WicFix-Logs", "WicFix-Protokolle" };     // the second one: up to 2.3.3
    static readonly string[] GogLayers = { "DISABLEDWM", "HIGHDPIAWARE" };
    static readonly Regex CompatMode = new Regex(@"^(WIN95|WIN98|WIN4SP5|NT4SP5|WIN2000|WINXP|WINXPSP[1-3]|WINSRV\w+|VISTARTM|VISTASP[12]|WIN7RTM|WIN8RTM|WIN81RTM|256COLOR|16BITCOLOR|640X480)$", RegexOptions.IgnoreCase);
    static readonly Encoding Utf8 = new UTF8Encoding(false);

    readonly IFront front;
    public bool De, NoRegistry, HadError;
    public string GamePath = "";
    public byte[] Dll;                    // the version.dll to install
    public DllInfo Src;
    public readonly List<string> Out = new List<string>();
    bool stateWritable = true;

    class RegChange { public string Hive, Key, Name, Old, New; }
    readonly List<RegChange> regChanges = new List<RegChange>();

    public Engine(IFront f) { front = f; }

    // ---- output

    public string T(string de, string en) { return De ? de : en; }
    public static string Line(Kind k, string t)
    {
        return (k == Kind.Ok ? "  [OK] " : k == Kind.Info ? "       " : k == Kind.Warn ? "  [!]  " : k == Kind.Fail ? "  [X]  " : "") + t;
    }
    void Say(Kind k, string t)
    {
        if (k == Kind.Head) Out.Add("");
        Out.Add(Line(k, t));
        front.Say(k, t);
    }
    void Ok(string t) { Say(Kind.Ok, t); }
    void Info(string t) { Say(Kind.Info, t); }
    void Warn(string t) { Say(Kind.Warn, t); }
    void Fail(string t) { Say(Kind.Fail, t); }
    void Head(string t) { Say(Kind.Head, t); }
    static string F(string f, params object[] a) { return string.Format(f, a); }

    // ---- files

    static string Md5Of(byte[] b)
    {
        using (MD5 m = MD5.Create()) return BitConverter.ToString(m.ComputeHash(b)).Replace("-", "").ToLowerInvariant();
    }
    static string FileMd5(string p) { return Md5Of(File.ReadAllBytes(p)); }
    static bool IsReadOnly(string p) { return (File.GetAttributes(p) & FileAttributes.ReadOnly) != 0; }
    static void SetReadOnly(string p, bool on)
    {
        FileAttributes a = File.GetAttributes(p), n = on ? a | FileAttributes.ReadOnly : a & ~FileAttributes.ReadOnly;
        if (n != a) File.SetAttributes(p, n);
    }
    static bool SamePath(string a, string b)
    {
        return string.Equals(Path.GetFullPath(a).TrimEnd('\\'), Path.GetFullPath(b).TrimEnd('\\'), StringComparison.OrdinalIgnoreCase);
    }
    static string BackupDir(string g) { return Path.Combine(g, "WicFix-Backup"); }
    static string FreeName(string dir, string name)
    {
        return File.Exists(Path.Combine(dir, name)) ? name + "-" + DateTime.Now.ToString("yyyyMMdd-HHmmss") : name;
    }
    static bool IsWritable(string dir)
    {
#if TEST
        if (Environment.GetEnvironmentVariable("FORCE_ADMIN") != null) return false;
#endif
        string t = Path.Combine(dir, "wicfix_setup.tmp");
        try { File.WriteAllText(t, "x"); File.Delete(t); return true; } catch { return false; }
    }
    static bool IsAdmin { get { return new WindowsPrincipal(WindowsIdentity.GetCurrent()).IsInRole(WindowsBuiltInRole.Administrator); } }

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern bool DeleteFileW(string name);
    static void Unblock(string p) { DeleteFileW(p + ":Zone.Identifier"); }

    static Version ParseVersion(FileVersionInfo v)
    {
        try
        {
            Match m = Regex.Match(v.FileVersion ?? "", @"^\s*(\d{1,9})\s*[.,]\s*(\d{1,9})(?:\s*[.,]\s*(\d{1,9}))?(?:\s*[.,]\s*(\d{1,9}))?");
            if (m.Success)
            {
                int[] n = new int[4];
                for (int i = 0; i < 4; i++) n[i] = m.Groups[i + 1].Success ? int.Parse(m.Groups[i + 1].Value) : 0;
                return new Version(n[0], n[1], n[2], n[3]);
            }
            if (v.FileMajorPart != 0 || v.FileMinorPart != 0 || v.FileBuildPart != 0 || v.FilePrivatePart != 0)
                return new Version(v.FileMajorPart, v.FileMinorPart, v.FileBuildPart, v.FilePrivatePart);
        }
        catch { }
        return null;
    }
    public static DllInfo ReadDll(string p)
    {
        DllInfo r = new DllInfo();
        r.Exists = File.Exists(p);
        if (!r.Exists) return r;
        FileVersionInfo v = FileVersionInfo.GetVersionInfo(p);
        r.Product = v.ProductName ?? "";
        r.Version = v.FileVersion ?? "";
        r.Ver = ParseVersion(v);
        r.IsWicFix = r.Product.Equals("WicFix", StringComparison.OrdinalIgnoreCase);
        r.Md5 = FileMd5(p);
        return r;
    }
    public void UseDll(byte[] data)
    {
        Dll = data;
        Src = new DllInfo { Exists = true, IsWicFix = true, Product = "WicFix", Version = Ver, Ver = new Version(Ver + ".0"), Md5 = Md5Of(data) };
    }
    bool IsNewer(DllInfo d) { return d.IsWicFix && d.Ver != null && d.Ver > Src.Ver; }

    // ---- wic.exe

    static bool HasBuildString(byte[] b, int lf, uint imageBase)
    {
        byte[] want = Encoding.ASCII.GetBytes(BuildString);
        long rva = 0xD2738C - (long)imageBase;
        int n = BitConverter.ToUInt16(b, lf + 6), sec = lf + 0x18 + BitConverter.ToUInt16(b, lf + 0x14);
        for (int i = 0; i < n && sec + 40 * i + 40 <= b.Length; i++)
        {
            int s = sec + 40 * i;
            long vs = BitConverter.ToUInt32(b, s + 8), va = BitConverter.ToUInt32(b, s + 12), rs = BitConverter.ToUInt32(b, s + 16), raw = BitConverter.ToUInt32(b, s + 20);
            if (rva < va || rva >= va + Math.Max(vs, rs)) continue;
            long off = raw + rva - va;
            if (off + want.Length > b.Length) return false;
            for (int j = 0; j < want.Length; j++)
                if (b[off + j] != want[j]) return false;
            return true;
        }
        return false;
    }

    // gog, gog-other (GOG file with a changed header), variant (same build, other file) or unsupported
    public static ExeInfo ReadExe(string path)
    {
        byte[] b = File.ReadAllBytes(path);
        ExeInfo r = new ExeInfo { Md5 = Md5Of(b) };
        if (b.Length < 0x400 || b[0] != 0x4D || b[1] != 0x5A) return r;
        int lf = BitConverter.ToInt32(b, 0x3C);
        if (lf < 0x40 || lf > 0x3A0 || BitConverter.ToUInt32(b, lf) != 0x4550) return r;
        int opt = lf + 0x18;
        r.Laa = (b[lf + 0x16] & 0x20) != 0;
        r.Stamp = BitConverter.ToUInt32(b, lf + 8);
        r.Ep = BitConverter.ToUInt32(b, opt + 0x10);
        r.Soi = BitConverter.ToUInt32(b, opt + 0x38);
        uint ib = BitConverter.ToUInt32(b, opt + 0x1C);
        r.Header = BitConverter.ToUInt16(b, lf + 4) == 0x14C && BitConverter.ToUInt16(b, opt) == 0x10B && ib == 0x400000 &&
            r.Stamp == 0x4A2F7509 && r.Ep == 0x154303 && r.Soi == 0xB18000 && HasBuildString(b, lf, ib);
        b[lf + 0x16] &= 0xDF;
        for (int i = 0; i < 4; i++) b[opt + 0x40 + i] = 0;
        r.Norm = Md5Of(b);
        r.Kind = r.Md5 == Md5Gog || r.Md5 == Md5GogLaa ? "gog" : !r.Header ? "unsupported" : r.Norm == Md5GogNorm ? "gog-other" : "variant";
        return r;
    }

    void ShowExe(ExeInfo e, string path)
    {
        string fv = "";
        try { fv = FileVersionInfo.GetVersionInfo(path).FileVersion; } catch { }
        string laa = e.Laa ? T("mit 4-GB-Patch (LAA)", "with 4 GB patch (LAA)") : T("ohne 4-GB-Patch (LAA)", "without 4 GB patch (LAA)");
        if (e.Kind == "gog")
            Ok(T("wic.exe: GOG-Version 1.0.1.1 (b35), unterstützt, ", "wic.exe: GOG version 1.0.1.1 (b35), supported, ") + laa);
        else if (e.Kind == "gog-other")
            Ok(T("wic.exe: GOG-Version 1.0.1.1 (b35), Kopf von einem anderen Werkzeug geändert (LAA/Prüfsumme), unterstützt, ",
                 "wic.exe: GOG version 1.0.1.1 (b35), header changed by another tool (LAA/checksum), supported, ") + laa);
        else if (e.Kind == "variant")
        {
            Warn(T("wic.exe: gleicher Spiel-Build 1.0.1.1 (b35), aber nicht die getestete GOG-Datei (Steam, Retail oder verändert?), ",
                   "wic.exe: same game build 1.0.1.1 (b35), but not the tested GOG file (Steam, retail or changed?), ") + laa);
            Info(T("WicFix prüft jede Stelle vor dem Ändern und lässt Fixes aus, deren Bytes anders sind (steht dann in wicfix.log).",
                   "WicFix checks every place before it changes it and skips fixes whose bytes differ (listed in wicfix.log)."));
        }
        else
            Fail(F(T("wic.exe: Diese Spielversion wird nicht unterstützt (TimeDateStamp 0x{0:X8}, Einsprung 0x{1:X}, SizeOfImage 0x{2:X}; erwartet 0x4A2F7509 / 0x154303 / 0xB18000). WicFix bliebe inaktiv.",
                     "wic.exe: this game version is not supported (TimeDateStamp 0x{0:X8}, entry point 0x{1:X}, SizeOfImage 0x{2:X}; expected 0x4A2F7509 / 0x154303 / 0xB18000). WicFix would stay inactive."), e.Stamp, e.Ep, e.Soi));
        Info(F("md5 {0}, FileVersion '{1}'", e.Md5, fv));
    }

    static void SetLaaBit(string path, bool on)
    {
        using (FileStream fs = File.Open(path, FileMode.Open, FileAccess.ReadWrite, FileShare.None))
        {
            byte[] h = new byte[0x400];
            if (fs.Read(h, 0, h.Length) != h.Length) throw new Abort("wic.exe is too short");
            int lf = BitConverter.ToInt32(h, 0x3C);
            if (h[0] != 0x4D || h[1] != 0x5A || lf < 0x40 || lf > 0x3A0 || BitConverter.ToUInt32(h, lf) != 0x4550 ||
                BitConverter.ToUInt16(h, lf + 4) != 0x14C || BitConverter.ToUInt16(h, lf + 0x18) != 0x10B) throw new Abort("wic.exe is not a 32-bit PE file");
            fs.Position = lf + 0x16;
            fs.WriteByte((byte)(on ? h[lf + 0x16] | 0x20 : h[lf + 0x16] & 0xDF));
            fs.Flush(true);
        }
    }

    // ---- state file

    static string StatePath(string g) { return Path.Combine(BackupDir(g), "setup-state.ini"); }
    public static bool HasState(string g) { return File.Exists(StatePath(g)); }
    public static State ReadState(string g)
    {
        State s = new State();
        if (HasState(g))
            foreach (string l in File.ReadAllLines(StatePath(g), Utf8))
            {
                Match m = Regex.Match(l, "^([A-Za-z0-9_]+)=(.*)$");
                if (m.Success) s[m.Groups[1].Value] = m.Groups[2].Value;
            }
        return s;
    }
    void SaveState(string g, State s)
    {
        if (!stateWritable) return;
        Directory.CreateDirectory(BackupDir(g));
        s["date"] = DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss", System.Globalization.CultureInfo.InvariantCulture);
        s["setupVersion"] = Ver;
        List<string> l = new List<string>();
        l.Add("; WicFix-Setup: what the setup changed. \"Uninstall\" undoes exactly this. Please do not edit.");
        l.Add("[WicFix-Setup]");
        foreach (string k in s.Keys) l.Add(k + "=" + s[k]);
        File.WriteAllLines(StatePath(g), l.ToArray(), Utf8);
    }
    static bool HasChanges(State s)
    {
        return s["laaBySetup"] == "1" || s.Has("foreignVersionDll") || s.Has("gpuPrefNew") || s.Has("layersHKCUNew") || s.Has("layersHKLMNew");
    }

    // ---- registry

    static RegistryKey Hive(string h)
    {
        return RegistryKey.OpenBaseKey(h == "HKLM" ? RegistryHive.LocalMachine : RegistryHive.CurrentUser, RegistryView.Registry64);
    }
    static string GetReg(string h, string key, string name)
    {
        using (RegistryKey k = Hive(h).OpenSubKey(key))
        {
            object v = k == null ? null : k.GetValue(name, null);
            return v == null ? null : v.ToString();
        }
    }
    static void WriteReg(string h, string key, string name, string value)
    {
        using (RegistryKey k = Hive(h).CreateSubKey(key))
            if (value == null) k.DeleteValue(name, false); else k.SetValue(name, value, RegistryValueKind.String);
    }
    void SetReg(string h, string key, string name, string value)
    {
        string old = GetReg(h, key, name);
        WriteReg(h, key, name, value);
        regChanges.Add(new RegChange { Hive = h, Key = key, Name = name, Old = old, New = value });
    }
    void UndoRegChanges()
    {
        for (int i = regChanges.Count - 1; i >= 0; i--)
        {
            RegChange c = regChanges[i];
            if (Same(GetReg(c.Hive, c.Key, c.Name), c.New)) WriteReg(c.Hive, c.Key, c.Name, c.Old);
        }
        if (regChanges.Count > 0) Info(T("Registry-Änderungen dieses Laufs wurden zurückgenommen.", "This run's registry changes were taken back."));
    }
    static bool Same(string a, string b) { return string.Equals(a, b, StringComparison.OrdinalIgnoreCase); }
    static string FromNone(string v) { return v == "(none)" ? null : v; }
    static string ToNone(string v) { return v ?? "(none)"; }

    public class Gpu
    {
        public List<string> Names = new List<string>();
        public string Current, Pref;            // the value and its GpuPreference token
        public List<string> Tokens = new List<string>();
        public bool High { get { return Pref != null && Pref.Equals("GpuPreference=2", StringComparison.OrdinalIgnoreCase); } }
    }
    public static Gpu ReadGpu(string exePath)
    {
        Gpu r = new Gpu();
        try
        {
            using (ManagementObjectSearcher q = new ManagementObjectSearcher("SELECT Name, PNPDeviceID FROM Win32_VideoController"))
                foreach (ManagementBaseObject o in q.Get())
                    if ((o["PNPDeviceID"] as string ?? "").StartsWith("PCI\\", StringComparison.OrdinalIgnoreCase)) r.Names.Add(o["Name"] as string ?? "?");
        }
        catch { }
        r.Current = GetReg("HKCU", GpuKey, exePath);
        r.Tokens = (r.Current ?? "").Split(';').Select(x => x.Trim()).Where(x => x != "").ToList();
        r.Pref = r.Tokens.FirstOrDefault(x => x.StartsWith("GpuPreference=", StringComparison.OrdinalIgnoreCase));
        return r;
    }

    void StepGpu(string g, string exePath, State state, bool apply)
    {
        if (NoRegistry)
        {
            if (apply) Info(T("GPU-Einstellung: übersprungen (-NoRegistry).", "GPU preference: skipped (-NoRegistry)."));
            return;
        }
        Gpu gpu = ReadGpu(exePath);
        Info(F(T("Grafikchips: {0} ({1})", "Graphics chips: {0} ({1})"), gpu.Names.Count, string.Join(", ", gpu.Names)));
        if (gpu.High)
        {
            Ok(T("wic.exe nutzt laut Windows-Grafikeinstellung den Hochleistungs-Grafikchip.", "Windows graphics setting: wic.exe uses the high-performance graphics chip."));
            return;
        }
        if (gpu.Pref != null)
            Info(F(T("Windows-Grafikeinstellung für wic.exe: {0} (0 = Windows entscheidet, 1 = Stromsparen, 2 = Hochleistung)",
                     "Windows graphics setting for wic.exe: {0} (0 = let Windows decide, 1 = power saving, 2 = high performance)"), gpu.Pref));
        else if (!apply)
            Info(T("Keine Windows-Grafikeinstellung für wic.exe.", "No Windows graphics setting for wic.exe."));
        if (!apply) return;
        if (gpu.Pref != null)
        {
            if (!front.Ask(Q.GpuChange, T("Auf Hochleistung ändern?", "Change it to high performance?"), false)) return;
        }
        else if (gpu.Names.Count > 1)
        {
            if (!front.Ask(Q.GpuSet, T("Mehrere Grafikchips: wic.exe den Hochleistungs-Grafikchip nutzen lassen (Windows-Grafikeinstellung, hilft bei Laptops)?",
                                       "Several graphics chips: let wic.exe use the high-performance one (Windows graphics setting, helps on laptops)?"), true)) return;
        }
        else if (!front.Ask(Q.GpuSet, T("Nur ein Grafikchip gefunden. Die Hochleistungs-Einstellung trotzdem setzen?",
                                        "Only one graphics chip found. Set the high-performance setting anyway?"), false)) return;
        string neu = string.Join(";", gpu.Tokens.Where(x => x != gpu.Pref).Concat(new[] { "GpuPreference=2" })) + ";";
        SetReg("HKCU", GpuKey, exePath, neu);
        state["gpuPrefName"] = exePath;
        state["gpuPrefOld"] = ToNone(gpu.Current);
        state["gpuPrefNew"] = neu;
        SaveState(g, state);
        Ok(F(T("Windows-Grafikeinstellung gesetzt: {0} (vorher: {1})", "Windows graphics setting set: {0} (before: {1})"), neu, ToNone(gpu.Current)));
    }

    static List<string> Tokens(string v) { return Regex.Split(v ?? "", @"\s+").Where(x => x != "").ToList(); }
    static bool IsMarker(string t) { return Regex.IsMatch(t, "^[^A-Za-z0-9]+$"); }
    public List<string> CompatModes(string exePath)
    {
        return NoRegistry ? new List<string>() : Tokens(GetReg("HKCU", LayersKey, exePath)).Where(x => CompatMode.IsMatch(x)).ToList();
    }

    // Only compatibility modes are offered for removal: they can hide DirectX 10. Every other flag stays.
    void StepLayers(string g, string exePath, State state, bool apply)
    {
        if (NoRegistry) return;
        foreach (string h in new[] { "HKCU", "HKLM" })
        {
            string cur = GetReg(h, LayersKey, exePath);
            if (cur == null) continue;
            List<string> toks = Tokens(cur), modes = toks.Where(x => CompatMode.IsMatch(x)).ToList();
            List<string> other = toks.Where(x => !GogLayers.Contains(x, StringComparer.OrdinalIgnoreCase) && !IsMarker(x) && !CompatMode.IsMatch(x)).ToList();
            if (modes.Count == 0)
            {
                if (other.Count > 0)
                    Ok(F(T("Kompatibilitätsflags ({0}): {1} - kein Kompatibilitätsmodus; deine Einstellungen (z. B. als Administrator ausführen, DPI, Vollbildoptimierung) bleiben, wie sie sind.",
                           "Compatibility flags ({0}): {1} - no compatibility mode; your settings (e.g. run as administrator, DPI, fullscreen optimizations) stay as they are."), h, cur));
                else
                    Ok(F(T("Kompatibilitätsflags ({0}): {1} - von GOGs Installer, bleiben so.", "Compatibility flags ({0}): {1} - from GOG's installer, left as they are."), h, cur));
                continue;
            }
            Warn(F(T("Kompatibilitätsflags ({0}) für wic.exe: {1}", "Compatibility flags ({0}) for wic.exe: {1}"), h, cur));
            Info(F(T("Kompatibilitätsmodus: {0}. Solche Modi (z. B. Windows XP) können DirectX 10 verstecken oder stören; WicFix braucht sie nicht.",
                     "Compatibility mode: {0}. Such modes (e.g. Windows XP) can hide DirectX 10 or cause trouble; WicFix does not need them."), string.Join(" ", modes)));
            if (other.Count > 0)
                Info(F(T("Diese Flags bleiben auf jeden Fall (deine Wahl, z. B. als Administrator ausführen, DPI, Vollbildoptimierung): {0}",
                         "These flags stay in any case (your choice, e.g. run as administrator, DPI, fullscreen optimizations): {0}"), string.Join(" ", other)));
            if (!apply) continue;
            if (h == "HKLM" && !IsAdmin)
            {
                Info(T("Sie gelten für alle Benutzer: entfernen unter wic.exe > Eigenschaften > Kompatibilität > \"Einstellungen für alle Benutzer ändern\", oder das Setup als Administrator starten.",
                       "They apply to all users: remove them in wic.exe > Properties > Compatibility > \"Change settings for all users\", or start the setup as administrator."));
                continue;
            }
            if (!front.Ask(Q.Layers, F(T("Den Kompatibilitätsmodus ({0}) entfernen? Alle anderen Flags bleiben.", "Remove the compatibility mode ({0})? All other flags stay."), string.Join(" ", modes)), true)) continue;
            List<string> keep = toks.Where(x => !modes.Contains(x)).ToList();
            string neu = keep.Any(x => !IsMarker(x)) ? string.Join(" ", keep) : null;
            SetReg(h, LayersKey, exePath, neu);
            state["layersName"] = exePath;
            state["layers" + h + "Old"] = cur;
            state["layers" + h + "New"] = ToNone(neu);
            SaveState(g, state);
            Ok(F(T("Kompatibilitätsflags ({0}) jetzt: {1}", "Compatibility flags ({0}) now: {1}"), h, ToNone(neu)));
        }
    }

    void RestoreReg(string h, string key, string name, string old, string neu, string what)
    {
        string oldV = FromNone(old), newV = FromNone(neu), cur = GetReg(h, key, name);
        if (Same(cur, newV)) { WriteReg(h, key, name, oldV); Ok(F(T("{0}: wiederhergestellt ({1})", "{0}: restored ({1})"), what, ToNone(oldV))); }
        else if (Same(cur, oldV)) Ok(F(T("{0}: ist schon wie vor dem Setup", "{0}: already as before the setup"), what));
        else Warn(F(T("{0}: nach dem Setup geändert ({1}), bleibt so", "{0}: changed after the setup ({1}), left as it is"), what, ToNone(cur)));
    }
    void UndoRegistry(string g, State s)
    {
        if (!s.Has("gpuPrefNew") && !s.Has("layersHKCUNew") && !s.Has("layersHKLMNew")) return;
        if (NoRegistry)
        {
            Warn(T("Vom Setup geänderte Registry-Werte wurden nicht zurückgesetzt (-NoRegistry).", "Registry values changed by the setup were not restored (-NoRegistry)."));
            return;
        }
        if (s.Has("gpuPrefNew"))
        {
            RestoreReg("HKCU", GpuKey, s["gpuPrefName"], s["gpuPrefOld"], s["gpuPrefNew"], T("Windows-Grafikeinstellung", "Windows graphics setting"));
            foreach (string k in new[] { "gpuPrefName", "gpuPrefOld", "gpuPrefNew" }) s.Remove(k);
        }
        foreach (string h in new[] { "HKCU", "HKLM" })
        {
            if (!s.Has("layers" + h + "New")) continue;
            if (h == "HKLM" && !IsAdmin)
            {
                Warn(T("Kompatibilitätsflags (HKLM): zum Zurücksetzen das Setup als Administrator starten.", "Compatibility flags (HKLM): start the setup as administrator to restore them."));
                continue;
            }
            RestoreReg(h, LayersKey, s["layersName"], s["layers" + h + "Old"], s["layers" + h + "New"], F(T("Kompatibilitätsflags ({0})", "Compatibility flags ({0})"), h));
            s.Remove("layers" + h + "Old");
            s.Remove("layers" + h + "New");
        }
        if (!s.Has("layersHKCUNew") && !s.Has("layersHKLMNew")) s.Remove("layersName");
        SaveState(g, s);
    }

    // ---- game folder

    public static bool IsGameDir(string d)
    {
        try { return !string.IsNullOrEmpty(d) && File.Exists(Path.Combine(d, "wic.exe")); } catch { return false; }
    }
    string GogPath()
    {
        if (NoRegistry) return null;
        try
        {
            using (RegistryKey b = RegistryKey.OpenBaseKey(RegistryHive.LocalMachine, RegistryView.Registry32))
            using (RegistryKey k = b.OpenSubKey(@"SOFTWARE\GOG.com\Games\" + GogId))
                return k == null ? null : k.GetValue("PATH") as string;
        }
        catch { return null; }
    }
    public string FindGame()
    {
        if (GamePath != "") return CleanPath(GamePath);
        string own = AppDomain.CurrentDomain.BaseDirectory;
        if (IsGameDir(own)) return own;
        string p = GogPath();
        return IsGameDir(p) ? p : null;
    }
    static string CleanPath(string p) { return p.Trim().Trim('"'); }
    public static string FullDir(string d)
    {
        string f = Path.GetFullPath(d);
        return f.Length > 3 ? f.TrimEnd('\\') : f;
    }
    string SelectGame()
    {
        string c = FindGame();
        if (IsGameDir(c))
        {
            c = FullDir(c);
            Say(Kind.Text, F(T("Spielordner: {0}", "Game folder: {0}"), c));
            if (front.Ask(Q.Folder, T("Ist das der richtige Ordner?", "Is this the right folder?"), true)) return c;
        }
        else if (c != null) Fail(F(T("Kein wic.exe in {0}", "No wic.exe in {0}"), c));
        for (int i = 0; i < 3; i++)
        {
            string p = front.AskPath(T("Pfad zum Spielordner (mit wic.exe), leer = Abbruch", "Path to the game folder (with wic.exe), empty = cancel"));
            if (string.IsNullOrEmpty(p)) break;
            p = CleanPath(p);
            if (p.EndsWith("\\wic.exe", StringComparison.OrdinalIgnoreCase)) p = Path.GetDirectoryName(p);
            if (IsGameDir(p)) return FullDir(p);
            Fail(F(T("Kein wic.exe in {0}", "No wic.exe in {0}"), p));
        }
        if (c == null) Fail(T("Spielordner nicht gefunden (Parameter -GamePath).", "Game folder not found (use -GamePath)."));
        return null;
    }

    // same rule as WicFix itself: the language in goggame-*.info; null = no such file
    public static bool? GermanGame(string dir)
    {
        if (string.IsNullOrEmpty(dir) || !Directory.Exists(dir)) return null;
        foreach (string f in Directory.GetFiles(dir, "goggame-*.info"))
        {
            string txt;
            try { txt = File.ReadAllText(f); } catch { continue; }
            Match m = Regex.Match(txt, "\"language\"\\s*:\\s*\"([^\"]+)\"", RegexOptions.IgnoreCase);
            if (m.Success) return Regex.IsMatch(m.Groups[1].Value, "^(german|deutsch|de($|[-_]))", RegexOptions.IgnoreCase);
        }
        return null;
    }
    public void PickLanguage()
    {
        bool? g = GermanGame(FindGame());
        De = g ?? System.Globalization.CultureInfo.CurrentUICulture.TwoLetterISOLanguageName == "de";
    }

    public static string RunningGame()
    {
        List<string> n = new List<string>();
        foreach (string s in new[] { "wic", "wic_online", "wic_ds" })
            foreach (Process p in Process.GetProcessesByName(s)) { n.Add(p.ProcessName + ".exe"); p.Dispose(); }
        return n.Count == 0 ? null : string.Join(", ", n);
    }
    bool StopIfRunning()
    {
        string n = RunningGame();
        if (n == null) return false;
        Fail(F(T("Das Spiel läuft noch ({0}). Bitte zuerst beenden, dann das Setup neu starten.", "The game is still running ({0}). Please close it first, then start the setup again."), n));
        return true;
    }

    // [WicFix] DocumentsFolder of wicfix.ini, read the way WicFix reads it; null = not set or not usable
    static string DocFolderSetting(string g)
    {
        try
        {
            string ini = Path.Combine(g, "wicfix.ini"), sec = "", raw = null;
            if (!File.Exists(ini)) return null;
            foreach (string l in File.ReadAllLines(ini, Encoding.Default))
            {
                Match m = Regex.Match(l, @"^\s*\[([^\]]*)\]");
                if (m.Success) { sec = m.Groups[1].Value.Trim(); continue; }
                m = Regex.Match(l, @"^\s*DocumentsFolder\s*=(.*)$", RegexOptions.IgnoreCase);
                if (raw == null && Same(sec, "WicFix") && m.Success) raw = m.Groups[1].Value;
            }
            if (raw == null) return null;
            string v = raw.Trim();
            if (v.Length >= 2 && (v[0] == '"' || v[0] == '\'') && v[v.Length - 1] == v[0]) v = v.Substring(1, v.Length - 2);
            v = v.Trim(' ', '\t', '"');
            if (v == "") return null;
            v = Environment.ExpandEnvironmentVariables(v);
            if (!Regex.IsMatch(v, @"^([A-Za-z]:|\\\\)")) v = FullDir(g).TrimEnd('\\') + "\\" + v;
            string f = Path.GetFullPath(v);
            if (f.Length > 3) f = f.TrimEnd('\\', '/');
            return f.Length > 150 ? null : f;
        }
        catch { return null; }
    }
    static string WindowsDocs()
    {
        string d = Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments);
        return string.IsNullOrEmpty(d) ? Path.Combine(Environment.GetEnvironmentVariable("USERPROFILE") ?? "", "Documents") : d;
    }
    static DocMove FindDocMove(string g)
    {
        try
        {
            string d = DocFolderSetting(g), docs = WindowsDocs();
            if (d == null || SamePath(d, docs)) return null;
            string from = Path.Combine(d, "World in Conflict");
            return Directory.Exists(from) ? new DocMove { From = from, To = Path.Combine(docs, "World in Conflict") } : null;
        }
        catch { return null; }
    }
    void ShowDocMove(DocMove m, bool keptIni)
    {
        if (m == null) return;
        Warn(F(T("Profil, Spielstände und Optionen liegen in {0} (wicfix.ini: DocumentsFolder). Ohne WicFix nutzt das Spiel wieder {1}: dort fehlen sie, sie sind aber nicht weg.",
                 "Your profile, saves and options are in {0} (wicfix.ini: DocumentsFolder). Without WicFix the game uses {1} again: they are missing there, but they are not lost."), m.From, m.To));
        Info(F(T("Um sie weiter zu nutzen: den Inhalt von {0} nach {1} kopieren (einen vorhandenen Ordner {1} vorher sichern). Das Setup verschiebt keine Dateien.",
                 "To keep using them: copy the contents of {0} to {1} (back up an existing folder {1} first). The setup does not move any files."), m.From, m.To));
        if (keptIni) Info(T("wicfix.ini behält die Einstellung: nach einer neuen Installation nutzt das Spiel den Ordner wieder.", "wicfix.ini keeps the setting: after a new install the game uses that folder again."));
    }

    // where WicFix writes its logs when the game folder is not writable; the first one is used now
    static List<string> FallbackDirs()
    {
        List<string> r = new List<string>();
        foreach (string[] p in new[] { new[] { "USERPROFILE", "Documents" }, new[] { "OneDrive", "Documents" }, new[] { "OneDrive", "Dokumente" } })
        {
            string b = Environment.GetEnvironmentVariable(p[0]);
            if (string.IsNullOrEmpty(b)) continue;
            string d = b.TrimEnd('\\') + "\\" + p[1] + "\\World in Conflict";
            if (Directory.Exists(d) && !r.Any(x => SamePath(x, d))) r.Add(d);
        }
        return r;
    }
    static List<string> OldLogs(string dir)
    {
        return LogDirs.Select(n => Path.Combine(dir, n)).Where(Directory.Exists).SelectMany(Directory.GetFiles)
            .Where(f => Regex.IsMatch(Path.GetFileName(f), OldLogsRx, RegexOptions.IgnoreCase)).ToList();
    }
    void RemoveOldLogs(string dir)
    {
        List<string> old = OldLogs(dir);
        foreach (string f in old) { SetReadOnly(f, false); File.Delete(f); }
        if (old.Count > 0) Ok(F(T("{0} alte Protokolle gelöscht", "{0} old logs deleted"), old.Count));
        foreach (string n in LogDirs)
        {
            string o = Path.Combine(dir, n);
            if (!Directory.Exists(o)) continue;
            if (!Directory.EnumerateFileSystemEntries(o).Any()) Directory.Delete(o);
            else Info(F(T("{0} bleibt: Der Ordner enthält noch andere Dateien.", "{0} is kept: the folder still holds other files."), n));
        }
    }
    static List<string> FallbackLogs()
    {
        List<string> r = new List<string>();
        try
        {
            foreach (string d in FallbackDirs())
            {
                r.AddRange(LogNames.Select(n => Path.Combine(d, n)).Where(File.Exists));
                r.AddRange(OldLogs(d));
            }
        }
        catch { }
        return r;
    }

    // ---- checks, they change nothing

    public void ShowChecks(string g)
    {
        string sys = Environment.GetFolderPath(Environment.SpecialFolder.SystemX86);
        List<string> miss = new[] { "d3dx9_33.dll", "d3dx10_33.dll" }.Where(x => !File.Exists(Path.Combine(sys, x))).ToList();
        if (miss.Count > 0)
            Warn(F(T("Fehlt in {0}: {1}. Bitte die \"DirectX End-User Runtime (June 2010)\" von Microsoft installieren; ohne d3dx9_33.dll startet das Spiel nicht.",
                     "Missing in {0}: {1}. Please install the \"DirectX End-User Runtime (June 2010)\" from Microsoft; without d3dx9_33.dll the game does not start."), sys, string.Join(", ", miss)));
        else Ok(T("DirectX-Dateien d3dx9_33.dll und d3dx10_33.dll vorhanden.", "DirectX files d3dx9_33.dll and d3dx10_33.dll present."));
        if (File.Exists(Path.Combine(g, "wic_cl_hook.dll")))
            Warn(T("wic_cl_hook.dll gefunden (alter Nukem9-Fix): Solange sie im Spielordner liegt, bleibt WicFix inaktiv (beide ändern dieselben Stellen). WicFix enthält diese Fixes. Zum Entfernen: wic_cl_hook.dll löschen und in GOG Galaxy \"Überprüfen / Reparieren\" ausführen (holt GOGs dbghelp.dll zurück).",
                   "wic_cl_hook.dll found (old Nukem9 fix): while it is in the game folder, WicFix stays inactive (both change the same places). WicFix contains these fixes. To remove it: delete wic_cl_hook.dll and run \"Verify / Repair\" in GOG Galaxy (brings back GOG's dbghelp.dll)."));
        if (File.Exists(Path.Combine(g, "dbghelp_old.dll")))
            Warn(T("dbghelp_old.dll gefunden: Reste des Nukem9-Fixes (dessen dbghelp.dll-Lader). GOG Galaxy \"Überprüfen / Reparieren\" stellt GOGs dbghelp.dll wieder her.",
                   "dbghelp_old.dll found: remains of the Nukem9 fix (its dbghelp.dll loader). GOG Galaxy \"Verify / Repair\" restores GOG's dbghelp.dll."));
        try
        {
            string opt = Path.Combine(DocFolderSetting(g) ?? WindowsDocs(), @"World in Conflict\Game Options.txt");
            if (File.Exists(opt) && IsReadOnly(opt))
                Warn(F(T("\"Game Options.txt\" ist schreibgeschützt ({0}) - ein alter DirectX-10-Trick. WicFix hält DX10 selbst (KeepDX10Setting=1), und der Schreibschutz verhindert, dass das Spiel irgendeine Option speichert. Bitte entfernen: Rechtsklick > Eigenschaften > \"Schreibgeschützt\" abwählen.",
                         "\"Game Options.txt\" is read-only ({0}) - an old DirectX 10 trick. WicFix keeps DX10 itself (KeepDX10Setting=1), and read-only stops the game from saving any option. Please remove it: right-click > Properties > untick \"Read-only\"."), opt));
        }
        catch { }
        if (!NoRegistry)
        {
            object sac = null;
            try { using (RegistryKey k = Hive("HKLM").OpenSubKey(@"SYSTEM\CurrentControlSet\Control\CI\Policy")) sac = k.GetValue("VerifiedAndReputablePolicyState"); } catch { }
            if (sac is int && (int)sac == 1)
                Warn(T("Smart App Control ist an: Windows kann die unsignierte version.dll von WicFix blockieren.", "Smart App Control is on: Windows may block WicFix's unsigned version.dll."));
        }
        if (File.Exists(Path.Combine(g, "wicfix.ini")))
            Info(T("wicfix.ini vorhanden: deine Einstellungen bleiben, wie sie sind.", "wicfix.ini present: your settings stay as they are."));
    }

    void ShowDll(string g)
    {
        DllInfo d = ReadDll(Path.Combine(g, "version.dll"));
        if (!d.Exists) Info(T("WicFix ist nicht installiert (keine version.dll).", "WicFix is not installed (no version.dll)."));
        else if (d.IsWicFix) Ok(F(T("WicFix {0} ist installiert (version.dll).", "WicFix {0} is installed (version.dll)."), d.Version));
        else
            Warn(F(T("version.dll eines anderen Programms: \"{0}\" {1}. Die Installation verschiebt sie nach WicFix-Backup.",
                     "version.dll of another program: \"{0}\" {1}. Install moves it to WicFix-Backup."), d.Product, d.Version));
        Info(F(T("In diesem Setup: WicFix {0}", "In this setup: WicFix {0}"), Src.Version));
        if (IsNewer(d))
            Warn(F(T("Das installierte WicFix {0} ist neuer als das dieses Setups ({1}).", "The installed WicFix {0} is newer than the one of this setup ({1})."), d.Version, Src.Version));
    }

    // ---- file steps, with administrator rights if the folder needs them

    void SetLaa(string g, ExeInfo exe, State state)
    {
        string exePath = Path.Combine(g, "wic.exe"), dir = BackupDir(g), before = exe.Md5, name = "wic.exe.orig";
        if (File.Exists(Path.Combine(dir, name)) && FileMd5(Path.Combine(dir, name)) != before)
        {
            name = FreeName(dir, name);
            Warn(F(T("WicFix-Backup\\wic.exe.orig gehört zu einer anderen wic.exe und bleibt erhalten; neue Sicherung: {0}",
                     "WicFix-Backup\\wic.exe.orig belongs to another wic.exe and is kept; new backup: {0}"), name));
        }
        string bak = Path.Combine(dir, name);
        if (File.Exists(bak)) Ok(F(T("Sicherung vorhanden: WicFix-Backup\\{0} (md5 passt)", "Backup present: WicFix-Backup\\{0} (md5 matches)"), name));
        else
        {
            string tmp = bak + ".tmp";
            File.Copy(exePath, tmp, true);
            SetReadOnly(tmp, false);
            if (FileMd5(tmp) != before)
            {
                File.Delete(tmp);
                Fail(T("Die Sicherungskopie von wic.exe ist fehlerhaft: 4-GB-Patch nicht gesetzt.", "The backup copy of wic.exe is wrong: 4 GB patch not set."));
                HadError = true;
                return;
            }
            File.Move(tmp, bak);
            Ok(F(T("Sicherung: WicFix-Backup\\{0} (md5 geprüft)", "Backup: WicFix-Backup\\{0} (md5 checked)"), name));
        }
        bool ro = IsReadOnly(exePath);
        state["exeBackup"] = name;
        state["exeMd5Before"] = before;
        state["readOnlyBefore"] = ro ? "1" : "0";
        SaveState(g, state);
        string after;
        try
        {
            if (ro) SetReadOnly(exePath, false);
            SetLaaBit(exePath, true);
            byte[] b = File.ReadAllBytes(exePath);
            after = Md5Of(b);
            int lf = BitConverter.ToInt32(b, 0x3C);
            if ((b[lf + 0x16] & 0x20) == 0) throw new Abort("the flag is not set");
            b[lf + 0x16] &= 0xDF;
            if (Md5Of(b) != before) throw new Abort("wic.exe also changed in another place");
            if (before == Md5Gog && after != Md5GogLaa) throw new Abort("unexpected md5 " + after);
        }
        catch (Exception x)
        {
            try { if (FileMd5(exePath) != before) { SetReadOnly(exePath, false); File.Copy(bak, exePath, true); } } catch { }
            try { SetReadOnly(exePath, ro); } catch { }
            if (FileMd5(exePath) == before)
                Fail(F(T("4-GB-Patch fehlgeschlagen ({0}); wic.exe ist unverändert. Programme schließen, die wic.exe benutzen (Virenscanner?), und das Setup erneut starten.",
                         "4 GB patch failed ({0}); wic.exe is unchanged. Close programs that use wic.exe (antivirus?) and run the setup again."), x.Message));
            else
                Fail(F(T("4-GB-Patch fehlgeschlagen ({0}) und wic.exe ließ sich nicht zurückkopieren: bitte WicFix-Backup\\{1} von Hand nach wic.exe kopieren.",
                         "4 GB patch failed ({0}) and wic.exe could not be copied back: please copy WicFix-Backup\\{1} to wic.exe by hand."), x.Message, name));
            state["laaBySetup"] = "0";
            state["exeMd5After"] = before;
            SaveState(g, state);
            HadError = true;
            return;
        }
        if (ro) SetReadOnly(exePath, true);
        state["laaBySetup"] = "1";
        state["exeMd5After"] = after;
        SaveState(g, state);
        Ok(F(T("4-GB-Patch (LAA) gesetzt, md5 {0} geprüft.", "4 GB patch (LAA) set, md5 {0} verified."), after));
    }

    void InstallDll(string g, State state, Plan plan)
    {
        string dst = Path.Combine(g, "version.dll"), dir = BackupDir(g), moved = null;
        DllInfo d = ReadDll(dst);
        if (IsNewer(d) && d.Md5 != Src.Md5)
        {
            if (!plan.ReplaceNewer)
            {
                state["versionDll"] = "1";
                SaveState(g, state);
                Ok(F(T("Das neuere WicFix {0} bleibt installiert (dieses Setup bringt {1}).", "The newer WicFix {0} stays installed (this setup brings {1})."), d.Version, Src.Version));
                return;
            }
            string keep = FreeName(dir, "version.dll.wicfix-" + d.Ver), kp = Path.Combine(dir, keep);
            File.Copy(dst, kp, false);
            if (FileMd5(kp) != d.Md5) throw new Abort(F(T("Sicherung der neueren version.dll fehlerhaft: {0}", "The backup of the newer version.dll is wrong: {0}"), kp));
            Ok(F(T("Neuere version.dll (WicFix {0}) gesichert: WicFix-Backup\\{1}", "Newer version.dll (WicFix {0}) saved: WicFix-Backup\\{1}"), d.Version, keep));
        }
        if (d.Exists && !d.IsWicFix)
        {
            moved = FreeName(dir, "version.dll.foreign");
            File.Move(dst, Path.Combine(dir, moved));
            state["foreignVersionDll"] = moved;
            SaveState(g, state);
            Ok(F(T("Fremde version.dll (\"{0}\" {1}) nach WicFix-Backup\\{2} verschoben.", "Other version.dll (\"{0}\" {1}) moved to WicFix-Backup\\{2}."), d.Product, d.Version, moved));
        }
        if (d.IsWicFix && d.Md5 == Src.Md5)
            Ok(F(T("WicFix {0} ist schon installiert (version.dll gleich).", "WicFix {0} is already installed (same version.dll)."), Src.Version));
        else
        {
            try
            {
                if (d.IsWicFix) SetReadOnly(dst, false);
                File.WriteAllBytes(dst, Dll);
                if (FileMd5(dst) != Src.Md5) throw new Abort("copy check failed");
            }
            catch (Exception x)
            {
                if (moved != null)
                    try
                    {
                        if (File.Exists(dst)) File.Delete(dst);
                        File.Move(Path.Combine(dir, moved), dst);
                        state.Remove("foreignVersionDll");
                        SaveState(g, state);
                    }
                    catch { }
                throw new Abort(F(T("version.dll konnte nicht kopiert werden: {0}", "version.dll could not be copied: {0}"), x.Message));
            }
            if (d.IsWicFix) Ok(F(T("WicFix aktualisiert: {0} -> {1}", "WicFix updated: {0} -> {1}"), d.Version, Src.Version));
            else Ok(F(T("WicFix {0} installiert (version.dll).", "WicFix {0} installed (version.dll)."), Src.Version));
        }
        Unblock(dst);
        state["versionDll"] = "1";
        SaveState(g, state);
    }

    void InstallFiles(string g, Plan plan, State state)
    {
        stateWritable = true;
        SaveState(g, state);
        ExeInfo exe = ReadExe(Path.Combine(g, "wic.exe"));
        if (exe.Kind == "unsupported") throw new Abort("wic.exe changed during the setup");
        if (exe.Laa)
        {
            bool replaced = state["laaBySetup"] == "1" && exe.Md5 != state["exeMd5After"];
            if (!state.Has("laaBySetup") || replaced) { state["laaBySetup"] = "0"; state["exeMd5Before"] = state["exeMd5After"] = exe.Md5; }
            if (replaced)
                Info(T("wic.exe wurde nach dem letzten Setup ersetzt und hat einen 4-GB-Patch von anderer Stelle; das Setup zählt ihn nicht als seine Änderung.",
                       "wic.exe was replaced after the last setup run and has a 4 GB patch from elsewhere; the setup does not count it as its own change."));
            Ok(T("4-GB-Patch (LAA) ist schon gesetzt: wic.exe bleibt unverändert.", "4 GB patch (LAA) is already set: wic.exe stays unchanged."));
        }
        else if (plan.Laa) SetLaa(g, exe, state);
        else
        {
            state["laaBySetup"] = "0";
            state["exeMd5Before"] = state["exeMd5After"] = exe.Md5;
            Info(T("4-GB-Patch nicht gesetzt (deine Wahl). WicFix weist im Spiel darauf hin.", "4 GB patch not set (your choice). WicFix shows a hint in the game."));
        }
        SaveState(g, state);
        InstallDll(g, state, plan);
    }

    void UninstallFiles(string g, Plan plan, State state)
    {
        stateWritable = true;
        string dir = BackupDir(g), exePath = Path.Combine(g, "wic.exe"), cur = FileMd5(exePath), bak = null;
        if (state.Has("exeBackup") && File.Exists(Path.Combine(dir, state["exeBackup"]))) bak = Path.Combine(dir, state["exeBackup"]);
        if (state["laaBySetup"] == "1")
        {
            if (cur == state["exeMd5After"])
            {
                bool ro = IsReadOnly(exePath);
                try
                {
                    SetReadOnly(exePath, false);
                    if (bak != null && FileMd5(bak) == state["exeMd5Before"]) File.Copy(bak, exePath, true);
                    else SetLaaBit(exePath, false);
                }
                finally { SetReadOnly(exePath, ro); }
                cur = FileMd5(exePath);
                if (cur != state["exeMd5Before"])
                    throw new Abort(F(T("wic.exe ließ sich nicht sauber wiederherstellen (md5 {0}); die Sicherung liegt in WicFix-Backup.", "wic.exe could not be restored cleanly (md5 {0}); the backup is in WicFix-Backup."), cur));
                Ok(F(T("wic.exe wiederhergestellt (ohne 4-GB-Patch, md5 {0} geprüft).", "wic.exe restored (without 4 GB patch, md5 {0} verified)."), cur));
                state["laaBySetup"] = "0";
            }
            else if (cur == state["exeMd5Before"])
            {
                Ok(T("wic.exe ist schon wieder die Originaldatei.", "wic.exe is already the original file again."));
                state["laaBySetup"] = "0";
            }
            else
                Warn(T("wic.exe wurde nach dem Setup geändert (GOG-Update oder Reparatur?): sie bleibt so, damit nie eine neuere Datei ersetzt wird. Die alte Datei bleibt in WicFix-Backup; den Ordner kannst du selbst löschen, wenn du sie nicht brauchst.",
                       "wic.exe was changed after the setup (GOG update or repair?): it stays as it is, so a newer file is never replaced. The old file stays in WicFix-Backup; you can delete that folder yourself if you do not need it."));
            SaveState(g, state);
        }
        if (bak != null && state["laaBySetup"] != "1")
        {
            if (FileMd5(bak) == cur) { File.Delete(bak); state.Remove("exeBackup"); }
            else Info(F(T("WicFix-Backup\\{0} bleibt (anders als die jetzige wic.exe).", "WicFix-Backup\\{0} is kept (differs from the current wic.exe)."), state["exeBackup"]));
        }

        string dst = Path.Combine(g, "version.dll");
        DllInfo d = ReadDll(dst);
        if (d.IsWicFix)
        {
            SetReadOnly(dst, false);
            File.Delete(dst);
            Ok(F(T("WicFix {0} entfernt (version.dll).", "WicFix {0} removed (version.dll)."), d.Version));
        }
        else if (d.Exists) Info(F(T("version.dll ist nicht von WicFix (\"{0}\"): bleibt.", "version.dll is not WicFix (\"{0}\"): left as it is."), d.Product));
        else Info(T("Keine version.dll im Spielordner.", "No version.dll in the game folder."));
        state.Remove("versionDll");
        if (state.Has("foreignVersionDll"))
        {
            string f = Path.Combine(dir, state["foreignVersionDll"]);
            if (!File.Exists(f))
            {
                Warn(F(T("WicFix-Backup\\{0} fehlt.", "WicFix-Backup\\{0} is missing."), state["foreignVersionDll"]));
                state.Remove("foreignVersionDll");
            }
            else if (File.Exists(dst))
                Warn(T("Die andere version.dll bleibt in WicFix-Backup, weil wieder eine version.dll im Spielordner liegt.", "The other version.dll stays in WicFix-Backup because there is a version.dll in the game folder again."));
            else
            {
                File.Move(f, dst);
                state.Remove("foreignVersionDll");
                Ok(T("Die version.dll des anderen Programms ist zurück im Spielordner.", "The other program's version.dll is back in the game folder."));
            }
        }
        SaveState(g, state);

        if (plan.KeepIni) Info(T("wicfix.ini und Logs bleiben (ohne version.dll wirkungslos).", "wicfix.ini and the logs are kept (they do nothing without version.dll)."));
        else
        {
            foreach (string n in new[] { "wicfix.ini" }.Concat(LogNames))
            {
                string p = Path.Combine(g, n);
                if (File.Exists(p)) { SetReadOnly(p, false); File.Delete(p); Ok(F(T("{0} gelöscht", "{0} deleted"), n)); }
            }
            RemoveOldLogs(g);
        }

        if (!HasChanges(state) && !state.Has("exeBackup"))
        {
            if (HasState(g)) File.Delete(StatePath(g));
            if (Directory.Exists(dir))
            {
                if (!Directory.EnumerateFileSystemEntries(dir).Any()) { Directory.Delete(dir); Ok(T("WicFix-Backup entfernt.", "WicFix-Backup removed.")); }
                else Info(T("WicFix-Backup bleibt: es enthält noch andere Dateien.", "WicFix-Backup is kept: it still holds other files."));
            }
        }
        else
        {
            SaveState(g, state);
            Warn(T("WicFix-Backup\\setup-state.ini bleibt: nicht alles ließ sich rückgängig machen (siehe oben).", "WicFix-Backup\\setup-state.ini is kept: not everything could be undone (see above)."));
        }
    }

    // The file steps run in a second copy of this program with administrator rights. It reports through a text file.
    bool RunElevated(string mode, string g, Plan plan, State state)
    {
        Warn(T("Der Spielordner ist für dein Windows-Konto schreibgeschützt. Windows fragt jetzt nach Administratorrechten (nur für die Dateischritte).",
               "The game folder is not writable for your Windows account. Windows now asks for administrator rights (only for the file steps)."));
        string req = Path.Combine(Path.GetTempPath(), "WicFix-Setup-" + Guid.NewGuid().ToString("N") + ".json"), res = Path.ChangeExtension(req, ".txt");
        Dictionary<string, object> st = new Dictionary<string, object>(), o = new Dictionary<string, object>();
        foreach (string k in state.Keys) st[k] = state[k];
        o["Mode"] = mode; o["Game"] = g; o["De"] = De; o["State"] = st;
        o["Plan"] = new Dictionary<string, object> { { "Laa", plan.Laa }, { "ReplaceNewer", plan.ReplaceNewer }, { "KeepIni", plan.KeepIni } };
        File.WriteAllText(req, new JavaScriptSerializer().Serialize(o), Utf8);
        bool started = false, ok = false;
        try
        {
            ProcessStartInfo p = new ProcessStartInfo(Process.GetCurrentProcess().MainModule.FileName, F("-Elevated -RequestFile \"{0}\" -ResultFile \"{1}\"", req, res));
            p.Verb = "runas";
            p.UseShellExecute = true;
            using (Process c = Process.Start(p)) c.WaitForExit();
            started = true;
        }
        catch { Fail(T("Keine Administratorrechte erhalten: im Spielordner wurde nichts geändert.", "No administrator rights: nothing was changed in the game folder.")); }
        if (File.Exists(res))
        {
            foreach (string l in File.ReadAllLines(res, Utf8))
            {
                if (l == "#rc=0") ok = true;
                if (l.StartsWith("#rc=")) continue;
                Kind k = l.StartsWith("  [OK]") ? Kind.Ok : l.StartsWith("  [!]") ? Kind.Warn : l.StartsWith("  [X]") ? Kind.Fail : l.StartsWith("       ") ? Kind.Info : Kind.Text;
                Say(k, k == Kind.Text ? l : l.Substring(7));
            }
            File.Delete(res);
        }
        else if (started) Fail(T("Der Administrator-Teil hat kein Ergebnis geliefert.", "The administrator part returned no result."));
        try { File.Delete(req); } catch { }
        return ok;
    }

    public int ElevatedChild(string requestFile, string resultFile)
    {
        int rc = 2;
        try
        {
            Dictionary<string, object> o = (Dictionary<string, object>)new JavaScriptSerializer().DeserializeObject(File.ReadAllText(requestFile, Utf8));
            De = (bool)o["De"];
            Plan plan = new Plan();
            foreach (KeyValuePair<string, object> p in (Dictionary<string, object>)o["Plan"])
            {
                bool v = p.Value is bool && (bool)p.Value;
                if (p.Key == "Laa") plan.Laa = v;
                if (p.Key == "ReplaceNewer") plan.ReplaceNewer = v;
                if (p.Key == "KeepIni") plan.KeepIni = v;
            }
            State state = new State();
            foreach (KeyValuePair<string, object> p in (Dictionary<string, object>)o["State"]) state[p.Key] = Convert.ToString(p.Value);
            Say(Kind.Text, T("  (Dateischritte mit Administratorrechten)", "  (file steps with administrator rights)"));
            if ((string)o["Mode"] == "Install") InstallFiles((string)o["Game"], plan, state); else UninstallFiles((string)o["Game"], plan, state);
            rc = HadError ? 2 : 0;
        }
        catch (Exception x) { Fail(x.Message); }
        try { File.WriteAllLines(resultFile, new[] { "#rc=" + rc }.Concat(Out).ToArray(), Utf8); } catch { }
        return rc;
    }

    // ---- the three tasks

    public int Install()
    {
        string g = SelectGame();
        if (g == null || StopIfRunning()) return 1;
        string exePath = Path.Combine(g, "wic.exe");
        Head(T("Spieldatei", "Game file"));
        ExeInfo exe = ReadExe(exePath);
        ShowExe(exe, exePath);
        if (exe.Kind == "unsupported") { Fail(T("Abbruch: nichts wurde geändert.", "Aborted: nothing was changed.")); return 1; }
        string cancelled = T("Abgebrochen: nichts wurde geändert.", "Canceled: nothing was changed.");
        if (exe.Kind == "variant" && !front.Ask(Q.Variant, T("Trotzdem installieren?", "Install anyway?"), false)) { Say(Kind.Text, cancelled); return 1; }
        Head("WicFix (version.dll)");
        ShowDll(g);
        DllInfo d = ReadDll(Path.Combine(g, "version.dll"));
        Plan plan = new Plan();
        if (d.Exists && !d.IsWicFix)
        {
            Warn(T("Ein anderes Programm (z. B. ein ASI-Loader für eine andere Mod) nutzt version.dll. Es funktioniert danach nicht mehr; die Deinstallation stellt es wieder her.",
                   "Another program (e.g. an ASI loader of another mod) uses version.dll. It stops working; the uninstall puts it back."));
            if (!front.Ask(Q.Foreign, T("Die andere version.dll nach WicFix-Backup verschieben und WicFix installieren?", "Move the other version.dll to WicFix-Backup and install WicFix?"), true)) { Say(Kind.Text, cancelled); return 1; }
        }
        if (IsNewer(d) && d.Md5 != Src.Md5)
        {
            plan.ReplaceNewer = front.Ask(Q.ReplaceNewer, F(T("Trotzdem durch das ältere WicFix {0} ersetzen? Die neuere version.dll wird vorher in WicFix-Backup gesichert.",
                                                              "Replace it with the older WicFix {0} anyway? The newer version.dll is saved to WicFix-Backup first."), Src.Version), false);
            if (!plan.ReplaceNewer) Info(T("Die neuere version.dll bleibt; die übrigen Schritte laufen weiter.", "The newer version.dll stays; the other steps go on."));
        }
        Head(T("Prüfungen", "Checks"));
        State state = ReadState(g);
        ShowChecks(g);
        Head(T("Änderungen", "Changes"));
        if (!exe.Laa)
            plan.Laa = front.Ask(Q.Laa, T("4-GB-Patch (LAA) auf wic.exe setzen? Empfohlen: weniger Abstürze auf großen Karten. Vorher wird eine Sicherung angelegt.",
                                          "Set the 4 GB patch (LAA) on wic.exe? Recommended: fewer crashes on big maps. A backup is made first."), true);
        stateWritable = IsWritable(g);
        bool viaAdmin = !stateWritable;
        StepGpu(g, exePath, state, true);
        StepLayers(g, exePath, state, true);
        if (!viaAdmin) InstallFiles(g, plan, state);
        else if (!RunElevated("Install", g, plan, state)) { UndoRegChanges(); return 2; }
        ShowInstallDone(g, viaAdmin);
        return HadError ? 2 : 0;
    }

    public void ShowInstallDone(string g, bool viaAdmin)
    {
        Head(T("Fertig", "Done"));
        if (!viaAdmin)
            Info(T("Starte das Spiel wie gewohnt. Beim ersten Start legt WicFix wicfix.ini (Einstellungen) und wicfix.log im Spielordner an.",
                   "Start the game as usual. On the first start WicFix creates wicfix.ini (settings) and wicfix.log in the game folder."));
        else
        {
            string log = FallbackDirs().FirstOrDefault() ?? Path.Combine(Environment.GetEnvironmentVariable("USERPROFILE") ?? "", @"Documents\World in Conflict");
            Info(T("Starte das Spiel wie gewohnt.", "Start the game as usual."));
            Warn(T("Der Spielordner ist für dein Windows-Konto schreibgeschützt, und das Spiel läuft mit deinen Rechten (außer du startest es als Administrator). WicFix kann dort also nichts schreiben:",
                   "The game folder is not writable for your Windows account, and the game runs with your rights (unless you start it as administrator). So WicFix cannot write there:"));
            if (File.Exists(Path.Combine(g, "wicfix.ini")))
                Info(T("- Die vorhandene wicfix.ini wird gelesen, aber Änderungen (z. B. aus dem Cheat-Menü) werden nicht gespeichert.",
                       "- The existing wicfix.ini is read, but changes (e.g. from the cheat menu) are not saved."));
            else
                Info(T("- Es gibt keine wicfix.ini: WicFix nutzt die Standardeinstellungen, Änderungen im Cheat-Menü bleiben nicht erhalten.",
                       "- There is no wicfix.ini: WicFix uses the default settings, and cheat-menu changes are not kept."));
            Info(F(T("- Das Log schreibt WicFix nach {0} (den Ordner legt das Spiel beim ersten Start an).",
                     "- WicFix writes its log to {0} (the game creates that folder on its first start)."), Path.Combine(log, "wicfix.log")));
        }
        Info(T("WicFix findest du im Hauptmenü des Spiels. In einer Mission öffnet die Ende-Taste das kleine Menü.", "You find WicFix in the main menu of the game. In a mission the End key opens the small menu."));
        Info(T("Rückgängig machen: WicFix-Setup erneut starten und \"Deinstallieren\" wählen.", "To undo: start WicFix-Setup again and choose \"Uninstall\"."));
    }

    public int Uninstall()
    {
        string g = SelectGame();
        if (g == null || StopIfRunning()) return 1;
        State state = ReadState(g);
        if (HasState(g))
            Info(F(T("Installiert mit WicFix-Setup {0}, zuletzt geändert {1}.", "Installed with WicFix-Setup {0}, last change {1}."), state["setupVersion"], state["date"]));
        else
        {
            Warn(T("Keine Setup-Datei (WicFix-Backup\\setup-state.ini): WicFix wurde nicht mit diesem Setup installiert. Nur eine version.dll von WicFix wird entfernt; wic.exe und die Registry bleiben unverändert.",
                   "No setup file (WicFix-Backup\\setup-state.ini): WicFix was not installed with this setup. Only a WicFix version.dll is removed; wic.exe and the registry stay unchanged."));
            if (!front.Ask(Q.NoState, T("Fortfahren?", "Continue?"), true)) return 1;
        }
        DocMove move = FindDocMove(g);
        List<string> logs = FallbackLogs();
        if (logs.Count > 0)
            Info(F(T("WicFix-Logs in den Dokumenten (Spielordner war nicht beschreibbar): {0}", "WicFix logs in Documents (the game folder was not writable): {0}"), string.Join(", ", logs)));
        Plan plan = new Plan();
        plan.KeepIni = front.Ask(Q.KeepIni, T("Einstellungen (wicfix.ini) und Protokolle (wicfix.log, wicdebug.log, Ordner WicFix-Logs) behalten?",
                                              "Keep the settings (wicfix.ini) and logs (wicfix.log, wicdebug.log, folder WicFix-Logs)?"), true);
        stateWritable = IsWritable(g);
        Head(T("Rückgängig machen", "Undo"));
        UndoRegistry(g, state);
        if (stateWritable) UninstallFiles(g, plan, state);
        else if (!RunElevated("Uninstall", g, plan, state)) return 2;
        if (!plan.KeepIni)
        {
            foreach (string f in logs)
                try { SetReadOnly(f, false); File.Delete(f); Ok(F(T("{0} gelöscht", "{0} deleted"), f)); }
                catch (Exception x) { Warn(F(T("{0} ließ sich nicht löschen: {1}", "{0} could not be deleted: {1}"), f, x.Message)); }
            foreach (string d in FallbackDirs()) try { RemoveOldLogs(d); } catch { }
        }
        Head(T("Fertig", "Done"));
        Info(T("WicFix ist entfernt.", "WicFix is removed."));
        foreach (string d in FallbackDirs())
        {
            string m = Path.Combine(d, @"WicFix\Missions");
            if (Directory.Exists(m)) Info(F(T("Deine eigenen Missionen bleiben in {0}. Brauchst du sie nicht mehr, lösche den Ordner selbst.", "Your own missions stay in {0}. Delete the folder yourself if you no longer need them."), m));
        }
        ShowDocMove(move, plan.KeepIni);
        return 0;
    }

    public int Check()
    {
        string g = SelectGame();
        if (g == null) return 1;
        string run = RunningGame();
        if (run != null) Warn(F(T("Das Spiel läuft gerade ({0}).", "The game is running ({0})."), run));
        string exePath = Path.Combine(g, "wic.exe");
        Head(T("Spieldatei", "Game file"));
        ExeInfo exe = ReadExe(exePath);
        ShowExe(exe, exePath);
        Head("WicFix");
        ShowDll(g);
        State state = ReadState(g);
        if (HasState(g))
        {
            Info(F(T("Setup-Datei: WicFix-Setup {0}, zuletzt geändert {1}.", "Setup file: WicFix-Setup {0}, last change {1}."), state["setupVersion"], state["date"]));
            if (state["laaBySetup"] == "1")
            {
                if (exe.Md5 == state["exeMd5After"])
                    Info(F(T("4-GB-Patch vom Setup gesetzt (Sicherung WicFix-Backup\\{0}).", "4 GB patch set by the setup (backup WicFix-Backup\\{0})."), state["exeBackup"]));
                else if (!exe.Laa)
                    Warn(T("Der 4-GB-Patch des Setups fehlt wieder: wic.exe wurde ersetzt (z. B. durch \"Überprüfen / Reparieren\" in GOG Galaxy oder ein Update). Bitte noch einmal installieren.",
                           "The 4 GB patch set by the setup is gone: wic.exe was replaced (e.g. by \"Verify / Repair\" in GOG Galaxy or an update). Please run Install again."));
                else
                    Info(T("wic.exe wurde nach dem Setup ersetzt und hat einen 4-GB-Patch von anderer Stelle. Eine neue Installation gleicht die Setup-Datei an.",
                           "wic.exe was replaced after the setup and has a 4 GB patch from elsewhere. A new install updates the setup file."));
            }
            if (state.Has("foreignVersionDll")) Info(F(T("Andere version.dll gesichert: WicFix-Backup\\{0}", "Other version.dll saved: WicFix-Backup\\{0}"), state["foreignVersionDll"]));
        }
        Head(T("Prüfungen", "Checks"));
        StepGpu(g, exePath, state, false);
        StepLayers(g, exePath, state, false);
        ShowChecks(g);
        Say(Kind.Text, "");
        Say(Kind.Text, T("Nur geprüft: nichts wurde geändert.", "Check only: nothing was changed."));
        return exe.Kind == "unsupported" ? 1 : 0;
    }

    public int Run(string mode)
    {
        try { return mode == "Install" ? Install() : mode == "Uninstall" ? Uninstall() : Check(); }
        catch (Exception x)
        {
            Fail(F(T("Unerwarteter Fehler: {0}", "Unexpected error: {0}"), x.Message));
            Info(T("Was bis dahin geändert wurde, steht in WicFix-Backup\\setup-state.ini; \"Deinstallieren\" macht es rückgängig.",
                   "What was changed so far is recorded in WicFix-Backup\\setup-state.ini; \"Uninstall\" undoes it."));
            return 2;
        }
    }
}
