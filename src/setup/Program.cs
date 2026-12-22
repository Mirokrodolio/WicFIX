// WicFix setup: entry point and command line
using System;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;

[assembly: AssemblyTitle("WicFix Setup")]
[assembly: AssemblyProduct("WicFix Setup")]
[assembly: AssemblyDescription("Installs WicFix for World in Conflict: Complete Edition")]
[assembly: AssemblyCopyright("LGPL-3.0")]
[assembly: AssemblyVersion(Engine.Ver + ".0")]
[assembly: AssemblyFileVersion(Engine.Ver + ".0")]
[assembly: AssemblyInformationalVersion(Engine.Ver)]

class ConsoleFront : IFront
{
    [DllImport("kernel32.dll")] static extern bool AttachConsole(int pid);
    [DllImport("kernel32.dll")] static extern bool AllocConsole();
    [DllImport("kernel32.dll")] static extern int GetOEMCP();
    [DllImport("kernel32.dll")] static extern IntPtr GetStdHandle(int n);

    readonly TextWriter o;
    readonly TextReader i;
    public Engine E;
    public bool Yes;

    public ConsoleFront()
    {
        if (GetStdHandle(-11) == IntPtr.Zero && !AttachConsole(-1)) AllocConsole();
        Encoding oem = Encoding.GetEncoding(GetOEMCP());
        o = new StreamWriter(Console.OpenStandardOutput(), oem) { AutoFlush = true };
        i = new StreamReader(Console.OpenStandardInput(), oem);
    }
    public void Say(Kind k, string t)
    {
        if (k == Kind.Head) o.WriteLine();
        o.WriteLine(Engine.Line(k, t));
    }
    public bool Ask(Q id, string question, bool preset)
    {
        string hint = preset ? E.T("[J/n]", "[Y/n]") : E.T("[j/N]", "[y/N]");
        o.Write("  ?    " + question + " " + hint + " ");
        if (Yes)
        {
            o.WriteLine("-> " + (preset ? E.T("ja (Vorgabe, -Yes)", "yes (default, -Yes)") : E.T("nein (Vorgabe, -Yes)", "no (default, -Yes)")));
            return preset;
        }
        for (int n = 0; n < 5; n++)
        {
            string a = (i.ReadLine() ?? "").Trim().ToLowerInvariant();
            if (a == "") break;
            if (a == "j" || a == "ja" || a == "y" || a == "yes") return true;
            if (a == "n" || a == "nein" || a == "no") return false;
        }
        return preset;
    }
    public string AskPath(string question)
    {
        if (Yes) return null;
        o.Write("  " + question + ": ");
        return i.ReadLine();
    }
}

static class Program
{
    static string Arg(string[] a, string name)
    {
        for (int i = 0; i + 1 < a.Length; i++)
            if (a[i].Equals(name, StringComparison.OrdinalIgnoreCase)) return a[i + 1];
        return "";
    }
    static bool Has(string[] a, string name) { return Array.Exists(a, x => x.Equals(name, StringComparison.OrdinalIgnoreCase)); }

    public static byte[] Resource(string name)
    {
        using (Stream s = Assembly.GetExecutingAssembly().GetManifestResourceStream(name))
        using (MemoryStream m = new MemoryStream()) { s.CopyTo(m); return m.ToArray(); }
    }

    [STAThread]
    static int Main(string[] a)
    {
        string mode = Arg(a, "-Mode");
        bool child = Has(a, "-Elevated");
        if (!child && mode == "" && !Has(a, "-Yes") && !Has(a, "-Help") && !Has(a, "-Done")) return SetupWindow.Open(Arg(a, "-GamePath"), Has(a, "-NoRegistry"), Arg(a, "-Shots"));

        ConsoleFront f = new ConsoleFront();
        Engine e = new Engine(f) { GamePath = Arg(a, "-GamePath"), NoRegistry = Has(a, "-NoRegistry") };
        f.E = e;
        f.Yes = Has(a, "-Yes") || child;
        e.UseDll(Resource("version.dll"));
#if TEST
        if (Has(a, "-Done")) { e.ShowInstallDone(e.GamePath, Has(a, "-Admin")); return 0; }
#endif
        if (child) return e.ElevatedChild(Arg(a, "-RequestFile"), Arg(a, "-ResultFile"));
        e.PickLanguage();
        f.Say(Kind.Text, "WicFix-Setup " + Engine.Ver + " - World in Conflict: Complete Edition (GOG 1.0.1.1)");
        mode = mode.ToLowerInvariant();
        if (mode != "install" && mode != "uninstall" && mode != "check")
        {
            f.Say(Kind.Fail, e.T("Aufruf: WicFix-Setup -Mode Install|Uninstall|Check [-GamePath <Ordner>] [-Yes] [-NoRegistry]", "Usage: WicFix-Setup -Mode Install|Uninstall|Check [-GamePath <folder>] [-Yes] [-NoRegistry]"));
            return 1;
        }
        return e.Run(char.ToUpperInvariant(mode[0]) + mode.Substring(1));
    }
}
