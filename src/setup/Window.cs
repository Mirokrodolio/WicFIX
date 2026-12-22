// WicFix setup: the window
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Input;
using System.Windows.Markup;
using System.Windows.Media;
using System.Windows.Media.Animation;
using System.Windows.Media.Imaging;
using System.Windows.Shapes;
using System.Windows.Threading;
using Path = System.IO.Path;
using Drawn = System.Windows.Shapes.Path;

class SetupWindow : IFront
{
    static readonly Brush White = Brushes.White, Text = Col("#DCD9D4"), Soft = Col("#9C9995"), Lime = Col("#AEFF00"), Rust = Col("#F0A27C"), Red = Col("#FF6A4A"), Gold = Col("#FFD24A");

    readonly Window w;
    readonly string givenPath;
    readonly bool noRegistry;
    readonly byte[] dll = Program.Resource("version.dll");
    readonly Dictionary<Q, bool> answers = new Dictionary<Q, bool>();
    readonly DispatcherTimer timer = new DispatcherTimer { Interval = TimeSpan.FromSeconds(1.5) };
    readonly List<KeyValuePair<Kind, string>> said = new List<KeyValuePair<Kind, string>>();
    string game, running, task;
    bool de, busy, asked;
    int result;

    // what the last look at the game folder found
    ExeInfo exe;
    DllInfo have;
    Engine.Gpu gpu;
    List<string> modes;

    T Get<T>(string name) { return (T)w.FindName(name); }
    string L(string german, string english) { return de ? german : english; }
    static Brush Col(string s) { Brush b = (Brush)new BrushConverter().ConvertFromString(s); b.Freeze(); return b; }

    SetupWindow(string path, bool noReg)
    {
        givenPath = path;
        noRegistry = noReg;
        using (MemoryStream m = new MemoryStream(Program.Resource("Window.xaml"))) w = (Window)XamlReader.Load(m);
        using (MemoryStream m = new MemoryStream(Program.Resource("wicfix.ico"))) w.Icon = BitmapFrame.Create(m, BitmapCreateOptions.None, BitmapCacheOption.OnLoad);
        Engine e = NewEngine();
        string g = e.FindGame();
        game = Engine.IsGameDir(g) ? Engine.FullDir(g) : null;
        e.PickLanguage();
        de = e.De;
        DrawScene(Get<Canvas>("Scene"), 300, 640);
        double fit = Math.Min(SystemParameters.WorkArea.Width / w.Width, SystemParameters.WorkArea.Height / w.Height);
        if (fit < 1)
        {
            ((FrameworkElement)w.Content).LayoutTransform = new ScaleTransform(fit, fit);
            w.Width *= fit;
            w.Height *= fit;
        }

        Get<RadioButton>(de ? "LangDe" : "LangEn").IsChecked = true;
        Get<RadioButton>("LangDe").Checked += delegate { SetLanguage(true); };
        Get<RadioButton>("LangEn").Checked += delegate { SetLanguage(false); };
        Get<Border>("Bar").MouseLeftButtonDown += delegate { w.DragMove(); };
        Get<Grid>("Art").MouseLeftButtonDown += delegate { w.DragMove(); };
        Get<Button>("Min").Click += delegate { w.WindowState = WindowState.Minimized; };
        Get<Button>("Shut").Click += delegate { w.Close(); };
        Get<Button>("Finish").Click += delegate { if (asked) Start("Uninstall"); else w.Close(); };
        Get<Button>("Pick").Click += delegate { PickGame(); };
        Get<Button>("Go").Click += delegate { Start("Install"); };
        Get<Button>("Look").Click += delegate { Start("Check"); };
        Get<Button>("Remove").Click += delegate { AskRemove(); };
        Get<Button>("Back").Click += delegate { GoHome(); };
        Get<Button>("OpenDir").Click += delegate { if (game != null) Process.Start("explorer.exe", "\"" + game + "\""); };
        w.Closing += (s, a) => { if (busy) a.Cancel = true; };
        timer.Tick += delegate { string r = Engine.RunningGame(); if (!busy && r != running) { running = r; ShowHome(); } };
        GoHome();
        timer.Start();
    }

    Engine NewEngine()
    {
        Engine e = new Engine(this) { NoRegistry = noRegistry, GamePath = game ?? givenPath, De = de };
        e.UseDll(dll);
        return e;
    }

    void SetLanguage(bool german)
    {
        de = german;
        if (busy) return;
        ShowHome();
        if (asked) AskRemove();
        else if (Get<Grid>("Work").Visibility == Visibility.Visible)
        {
            if (task == "Check") Start("Check"); else ShowResult();
        }
    }

    // ---- first page

    void GoHome()
    {
        asked = false;
        answers.Clear();
        Look();
        Page(true);
        ShowHome();
    }
    void Page(bool home)
    {
        Get<Grid>("Home").Visibility = home ? Visibility.Visible : Visibility.Collapsed;
        Get<Grid>("Work").Visibility = home ? Visibility.Collapsed : Visibility.Visible;
    }
    void Look()
    {
        exe = null;
        have = null;
        gpu = null;
        modes = new List<string>();
        running = Engine.RunningGame();
        if (game == null) return;
        try
        {
            string p = Path.Combine(game, "wic.exe");
            exe = Engine.ReadExe(p);
            have = Engine.ReadDll(Path.Combine(game, "version.dll"));
            if (!noRegistry) { gpu = Engine.ReadGpu(p); modes = NewEngine().CompatModes(p); }
        }
        catch (Exception) { exe = null; }
    }
    void PickGame()
    {
        Microsoft.Win32.OpenFileDialog d = new Microsoft.Win32.OpenFileDialog { Filter = "World in Conflict (wic.exe)|wic.exe", Title = L("Wo liegt die wic.exe des Spiels?", "Where is the game's wic.exe?") };
        if (game != null) d.InitialDirectory = game;
        if (d.ShowDialog(w) != true) return;
        game = Engine.FullDir(Path.GetDirectoryName(d.FileName));
        GoHome();
    }

    void ShowHome()
    {
        Version mine = new Version(Engine.Ver + ".0");
        bool wf = have != null && have.IsWicFix, ok = exe != null && exe.Kind != "unsupported";
        bool newer = wf && have.Ver != null && have.Ver > mine, same = wf && have.Ver == mine;
        Get<TextBlock>("ArtText").Text = L("Fixes, Koop-Kampagne, Überleben und Missionseditor für World in Conflict", "Fixes, co-op campaign, survival and mission editor for World in Conflict");
        Get<TextBlock>("ArtVersion").Text = "Version " + Engine.Ver;
        Get<TextBlock>("Title").Text = game == null ? L("Wo liegt das Spiel?", "Where is the game?") : same || newer ? L("WicFix ist installiert", "WicFix is installed")
            : wf ? L("Neue Version von WicFix", "New version of WicFix") : L("WicFix installieren", "Install WicFix");
        Get<TextBlock>("Sub").Text = game == null ? L("Ich habe World in Conflict nicht von selbst gefunden. Zeig mir die wic.exe.", "World in Conflict was not found automatically. Please show me its wic.exe.")
            : same || newer ? F(L("Version {0}. Hier kannst du es reparieren oder entfernen.", "Version {0}. You can repair or remove it here."), have.Version)
            : wf ? F(L("Installiert ist {0}, dieses Setup bringt {1}. Deine Einstellungen bleiben.", "You have {0}, this setup brings {1}. Your settings stay."), have.Version, Engine.Ver)
            : L("Alles lässt sich hier später wieder rückgängig machen.", "You can undo everything here later.");
        Get<TextBlock>("FolderHead").Text = L("Spielordner", "Game folder");
        Get<TextBlock>("Folder").Text = game ?? L("noch keiner gewählt", "none chosen yet");
        Get<TextBlock>("Folder").ToolTip = game;
        TextBlock st = Get<TextBlock>("FolderState");
        st.Text = game == null ? "" : exe == null ? L("wic.exe lässt sich nicht lesen", "wic.exe cannot be read")
            : exe.Kind == "variant" ? L("Version 1.0.1.1, aber nicht die getestete GOG-Datei", "Version 1.0.1.1, but not the tested GOG file")
            : ok ? L("✓  GOG-Version 1.0.1.1, wird unterstützt", "✓  GOG version 1.0.1.1, supported") : L("Diese Spielversion wird nicht unterstützt", "This game version is not supported");
        st.Foreground = ok ? exe.Kind == "variant" ? Gold : Lime : Red;
        Get<Button>("Pick").Content = game == null ? L("wic.exe suchen …", "Find wic.exe …") : L("Ändern …", "Change …");

        StackPanel o = Get<StackPanel>("Opts"), n = Get<StackPanel>("Notes");
        o.Children.Clear();
        n.Children.Clear();
        if (ok)
        {
            if (exe.Laa) Fixed(o, L("4-GB-Patch", "4 GB patch"), L("Schon gesetzt.", "Already set."));
            else Option(o, Q.Laa, true, L("4-GB-Patch", "4 GB patch"), L("Weniger Abstürze auf großen Karten. Die originale wic.exe wird vorher gesichert.", "Fewer crashes on big maps. The original wic.exe is backed up first."));
            if (gpu != null && gpu.High) Fixed(o, L("Starker Grafikchip", "High-performance graphics"), L("Windows nutzt ihn schon für das Spiel.", "Windows already uses it for the game."));
            else if (gpu != null && (gpu.Names.Count > 1 || gpu.Pref != null))
                Option(o, gpu.Pref != null ? Q.GpuChange : Q.GpuSet, gpu.Pref == null, L("Starker Grafikchip", "High-performance graphics"),
                       L("Windows soll für das Spiel den schnellen Chip nehmen. Hilft bei Laptops.", "Makes Windows use the fast graphics chip for the game. Helps on laptops."));
            if (modes.Count > 0)
                Option(o, Q.Layers, true, L("Kompatibilitätsmodus entfernen", "Remove the compatibility mode"),
                       F(L("Eingestellt ist {0}. Das kann DirectX 10 verstecken.", "It is set to {0}. That can hide DirectX 10."), string.Join(" ", modes)));
            if (newer) Option(o, Q.ReplaceNewer, false, L("Durch die ältere Version ersetzen", "Replace it with the older version"), F(L("Installiert ist {0}, dieses Setup hat {1}.", "You have {0}, this setup has {1}."), have.Version, Engine.Ver));
            if (exe.Kind == "variant")
                Option(o, Q.Variant, false, L("Trotzdem installieren", "Install anyway"), L("Getestet ist nur die GOG-Version. WicFix lässt Fixes aus, die nicht passen.", "Only the GOG version is tested. WicFix skips fixes that do not fit."));
            if (have.Exists && !wf)
                Note(n, Gold, F(L("Hier liegt schon eine version.dll von „{0}“. Sie kommt in den Ordner WicFix-Backup und beim Deinstallieren zurück.", "There is already a version.dll of \"{0}\". It goes to the folder WicFix-Backup and comes back when you uninstall."), have.Product));
        }
        Get<Border>("OptPlate").Visibility = o.Children.Count > 0 ? Visibility.Visible : Visibility.Collapsed;
        if (running != null) Note(n, Red, F(L("Das Spiel läuft noch ({0}). Bitte beende es, dann geht es hier von selbst weiter.", "The game is still running ({0}). Please close it, then you can continue here."), running));
        if (game != null)
        {
            said.Clear();
            try { NewEngine().ShowChecks(game); } catch (Exception) { }
            foreach (KeyValuePair<Kind, string> s in said) if (s.Key == Kind.Warn) Note(n, Gold, s.Value);
        }

        if (n.Children.Count == 0 && !same && !newer) Features(n);

        Button go = Get<Button>("Go");
        go.Content = same ? L("Noch einmal installieren", "Install again") : wf && !newer ? L("Aktualisieren", "Update") : L("Installieren", "Install");
        go.IsEnabled = ok && running == null && (exe.Kind != "variant" || Answer(Q.Variant, false));
        Button rm = Get<Button>("Remove");
        rm.Content = L("Deinstallieren", "Uninstall");
        rm.Visibility = wf || (game != null && Engine.HasState(game)) ? Visibility.Visible : Visibility.Collapsed;
        rm.IsEnabled = running == null;
        Get<Button>("Look").Content = L("Nur prüfen", "Check only");
        Get<Button>("Look").IsEnabled = game != null;
    }

    static string F(string f, params object[] a) { return string.Format(f, a); }
    bool Answer(Q id, bool preset) { bool v; return answers.TryGetValue(id, out v) ? v : preset; }

    static StackPanel TwoLines(string head, string text)
    {
        StackPanel p = new StackPanel();
        p.Children.Add(new TextBlock { Text = head, FontSize = 16, Foreground = White });
        p.Children.Add(new TextBlock { Text = text, FontSize = 13, Foreground = Soft, TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 2, 0, 0) });
        return p;
    }
    static void Divide(Panel o)
    {
        if (o.Children.Count > 0) o.Children.Add(new Rectangle { Height = 1, Fill = Col("#2A2A2D") });
    }
    void Option(Panel o, Q id, bool preset, string head, string text)
    {
        Divide(o);
        CheckBox c = new CheckBox { Style = (Style)w.FindResource("Switch"), IsChecked = Answer(id, preset), Content = TwoLines(head, text) };
        answers[id] = c.IsChecked == true;
        c.Click += delegate { answers[id] = c.IsChecked == true; if (id == Q.Variant) ShowHome(); };
        o.Children.Add(c);
    }
    static void Fixed(Panel o, string head, string text)
    {
        Divide(o);
        Grid g = new Grid { Margin = new Thickness(14, 9, 14, 9) };
        g.Children.Add(TwoLines(head, text));
        g.Children.Add(new TextBlock { Text = "✓", Foreground = Lime, FontSize = 20, HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(0, 0, 11, 0) });
        o.Children.Add(g);
    }
    static void Note(Panel p, Brush col, string text)
    {
        p.Children.Add(new Border
        {
            BorderBrush = col, BorderThickness = new Thickness(3, 0, 0, 0), Background = Col("#17150F"), Padding = new Thickness(12, 8, 12, 9), Margin = new Thickness(0, 8, 0, 0),
            Child = new TextBlock { Text = text, FontSize = 13, TextWrapping = TextWrapping.Wrap, Foreground = Text }
        });
    }

    void Features(Panel p)
    {
        string[] t =
        {
            L("Läuft stabiler", "More stable"), L("Fixes für Abstürze, DirectX 10 und neue Rechner.", "Fixes for crashes, DirectX 10 and new PCs."),
            L("Kampagne zu zweit", "Campaign for two"), L("Über das Internet oder im Heimnetz.", "Over the internet or at home."),
            L("Überleben", "Survival"), L("Welle um Welle, allein oder zu zweit.", "Wave after wave, alone or with a friend."),
            L("Missionseditor", "Mission editor"), L("Eigene Missionen bauen und teilen.", "Build your own missions and share them."),
        };
        UniformGrid g = new UniformGrid { Columns = 2, Margin = new Thickness(0, 10, 0, 0) };
        for (int i = 0; i < t.Length; i += 2)
        {
            StackPanel s = TwoLines(t[i], t[i + 1]);
            s.Margin = new Thickness(12, 0, 6, 0);
            g.Children.Add(new Border { BorderBrush = Col("#8A3B20"), BorderThickness = new Thickness(2, 0, 0, 0), Margin = new Thickness(0, 8, 10, 8), Child = s });
        }
        p.Children.Add(g);
    }

    // ---- second page: question, progress, result

    void AskRemove()
    {
        asked = true;
        Page(false);
        Sign("M0,0 V15 M0,20 V24", L("WicFix entfernen?", "Remove WicFix?"), L("Das Setup macht genau das rückgängig, was es geändert hat.", "The setup undoes exactly what it changed."));
        Get<Border>("Track").Visibility = Visibility.Collapsed;
        StackPanel p = Get<StackPanel>("Lines");
        p.Children.Clear();
        Option(p, Q.KeepIni, true, L("Einstellungen und Protokolle behalten", "Keep settings and logs"), L("Praktisch, wenn du WicFix später wieder installierst.", "Useful if you install WicFix again later."));
        Add(p, Kind.Info, L("Die originale wic.exe kommt zurück. Spielstände und eigene Missionen bleiben, wo sie sind.", "The original wic.exe comes back. Saves and your own missions stay where they are."));
        Buttons(L("Entfernen", "Remove"), true, false);
    }
    void Buttons(string main, bool back, bool folder)
    {
        Button f = Get<Button>("Finish"), b = Get<Button>("Back"), o = Get<Button>("OpenDir");
        f.Content = main;
        b.Content = L("Zurück", "Back");
        o.Content = L("Spielordner öffnen", "Open the game folder");
        f.Visibility = main == null ? Visibility.Collapsed : Visibility.Visible;
        b.Visibility = back ? Visibility.Visible : Visibility.Collapsed;
        o.Visibility = folder ? Visibility.Visible : Visibility.Collapsed;
    }
    void Sign(string path, string title, string sub)
    {
        Get<Border>("Mark").Visibility = path == null ? Visibility.Collapsed : Visibility.Visible;
        if (path != null) Get<Drawn>("MarkPath").Data = Geometry.Parse(path);
        Get<TextBlock>("WorkTitle").Text = title;
        Get<TextBlock>("WorkSub").Text = sub;
        Get<TextBlock>("WorkSub").Visibility = string.IsNullOrEmpty(sub) ? Visibility.Collapsed : Visibility.Visible;
    }

    void Start(string what)
    {
        if (busy || game == null) return;
        busy = true;
        asked = false;
        task = what;
        said.Clear();
        Get<StackPanel>("Lines").Children.Clear();
        Page(false);
        Sign(null, what == "Install" ? L("Wird installiert …", "Installing …") : what == "Uninstall" ? L("Wird entfernt …", "Removing …") : L("Wird geprüft …", "Checking …"), "");
        Buttons(null, false, false);
        Get<Border>("Track").Visibility = Visibility.Visible;
        TranslateTransform t = new TranslateTransform();
        Get<Rectangle>("Runner").RenderTransform = t;
        t.BeginAnimation(TranslateTransform.XProperty, new DoubleAnimation(-120, 570, TimeSpan.FromSeconds(1.2)) { RepeatBehavior = RepeatBehavior.Forever });
        Engine e = NewEngine();
        Thread th = new Thread(delegate ()
        {
            int rc = e.Run(what);
            w.Dispatcher.BeginInvoke((Action)delegate { result = rc; busy = false; ShowResult(); });
        });
        th.SetApartmentState(ApartmentState.STA);
        th.IsBackground = true;
        th.Start();
    }
    void ShowResult()
    {
        const string yes = "M0,9 L8,17 L22,0", no = "M0,0 L17,17 M17,0 L0,17";
        bool warned = said.Any(s => s.Key == Kind.Warn);
        Get<Border>("Track").Visibility = Visibility.Collapsed;
        if (result != 0) Sign(no, task == "Check" ? L("Das passt nicht", "This does not fit") : L("Das hat nicht geklappt", "That did not work"), L("Unten steht, woran es lag.", "The reason is below."));
        else if (task == "Install") Sign(yes, L("Fertig, viel Spaß!", "Done, have fun!"), L("Starte das Spiel wie immer. WicFix steht im Hauptmenü, in einer Mission drückst du die Taste Ende.", "Start the game as always. WicFix is in the main menu, in a mission press the End key."));
        else if (task == "Uninstall") Sign(yes, L("WicFix ist entfernt", "WicFix is removed"), "");
        else Sign(yes, warned ? L("Läuft, mit Hinweisen", "Fine, with a few notes") : L("Alles in Ordnung", "Everything is fine"), L("Es wurde nichts geändert.", "Nothing was changed."));
        Look();
        Buttons(L("Schließen", "Close"), true, result == 0);
        Get<ScrollViewer>("LogScroll").ScrollToTop();
    }

    static void Add(Panel p, Kind k, string text)
    {
        if (text == "") return;
        if (k == Kind.Head) { p.Children.Add(new TextBlock { Text = text, Foreground = Rust, FontSize = 14, Margin = new Thickness(0, p.Children.Count > 0 ? 12 : 0, 0, 4) }); return; }
        Grid g = new Grid { Margin = new Thickness(0, 2, 0, 2) };
        g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(22) });
        g.ColumnDefinitions.Add(new ColumnDefinition());
        g.Children.Add(new TextBlock { Text = k == Kind.Ok ? "✓" : k == Kind.Warn ? "!" : k == Kind.Fail ? "✕" : "", Foreground = k == Kind.Ok ? Lime : k == Kind.Warn ? Gold : Red, FontWeight = FontWeights.Bold });
        TextBlock t = new TextBlock { Text = text, FontSize = 13, TextWrapping = TextWrapping.Wrap, Foreground = k == Kind.Info || k == Kind.Text ? Soft : Text };
        Grid.SetColumn(t, 1);
        g.Children.Add(t);
        p.Children.Add(g);
    }

    // ---- the engine asks and reports here

    public void Say(Kind k, string t)
    {
        if (!w.Dispatcher.CheckAccess()) { w.Dispatcher.Invoke((Action)delegate { Say(k, t); }); return; }
        said.Add(new KeyValuePair<Kind, string>(k, t));
        if (busy) Add(Get<StackPanel>("Lines"), k, t);
    }
    public bool Ask(Q id, string question, bool preset) { return id == Q.Folder || Answer(id, preset); }
    public string AskPath(string question) { return null; }

    // ---- the picture on the left

    static void DrawScene(Canvas c, double W, double H)
    {
        GradientStopCollection sky = new GradientStopCollection();
        foreach (string s in new[] { "#0D1217 0", "#1E2529 0.22", "#4A3A32 0.42", "#A7582E 0.56", "#E9A35A 0.655", "#F6D08E 0.7" })
            sky.Add(new GradientStop((Color)ColorConverter.ConvertFromString(s.Split(' ')[0]), double.Parse(s.Split(' ')[1], System.Globalization.CultureInfo.InvariantCulture)));
        c.Children.Add(new Rectangle { Width = W, Height = H, Fill = new LinearGradientBrush(sky, 90) });
        double sx = W * 0.62, sy = H * 0.625;
        RadialGradientBrush glow = new RadialGradientBrush(Color.FromArgb(230, 255, 236, 190), Color.FromArgb(0, 255, 160, 80));
        Ellipse sun = new Ellipse { Width = 360, Height = 260, Fill = glow };
        Canvas.SetLeft(sun, sx - 180);
        Canvas.SetTop(sun, sy - 130);
        c.Children.Add(sun);

        Random r = new Random(7);
        string[] tone = { "#6B4432", "#3B2A24", "#1A1716", "#0A0A0B" };
        for (int layer = 0; layer < 4; layer++)
        {
            double b = H * (0.66 + 0.045 * layer), size = 5 + layer * 7;
            StreamGeometry g = new StreamGeometry();
            using (StreamGeometryContext x = g.Open())
            {
                x.BeginFigure(new Point(0, H), true, true);
                double px = -10;
                while (px < W + 20)
                {
                    double y = b + Math.Sin(px / (70.0 - layer * 8) + layer * 2.1) * (12 - layer) + Math.Sin(px / 23.0 + layer) * 3;
                    double h = size * (0.7 + r.NextDouble() * 1.1), half = h * 0.24;
                    x.LineTo(new Point(px, y), false, false);
                    for (int k = 3; k > 0; k--)           // a fir: three steps up, three down
                    {
                        x.LineTo(new Point(px + half * (1 - k / 3.0), y - h * (1 - k / 3.0)), false, false);
                        x.LineTo(new Point(px + half * (1.25 - k / 3.0), y - h * (1.12 - k / 3.0)), false, false);
                    }
                    x.LineTo(new Point(px + half * 1.25, y - h * 1.15), false, false);
                    for (int k = 1; k <= 3; k++) x.LineTo(new Point(px + half * (1.5 + k / 3.0), y - h * (1 - k / 3.0)), false, false);
                    px += half * 2.5 + (r.NextDouble() < 0.18 ? size * 1.4 : r.NextDouble() * size * 0.25);
                }
                x.LineTo(new Point(W, H), false, false);
            }
            c.Children.Add(new Drawn { Data = g, Fill = Col(tone[layer]) });
        }

        Brush line = Col("#26FFFFFF"), mark = Col("#B0F0A27C");
        for (double p = 50; p < W; p += 50) c.Children.Add(new Line { X1 = p, X2 = p, Y1 = 0, Y2 = H, Stroke = Col("#0EFFFFFF"), StrokeThickness = 1 });
        for (double p = 40; p < H; p += 50) c.Children.Add(new Line { X1 = 0, X2 = W, Y1 = p, Y2 = p, Stroke = Col("#0EFFFFFF"), StrokeThickness = 1 });
        double cx = 150, cy = 190;
        foreach (double q in new[] { 104.0, 72.0, 30.0 })
        {
            Ellipse e = new Ellipse { Width = q * 2, Height = q * 2, Stroke = q == 72 ? mark : line, StrokeThickness = q == 72 ? 2 : 1 };
            if (q == 72) e.StrokeDashArray = new DoubleCollection(new[] { 14.0, 5.0 });
            Canvas.SetLeft(e, cx - q);
            Canvas.SetTop(e, cy - q);
            c.Children.Add(e);
        }
        c.Children.Add(new Drawn { Data = Geometry.Parse(F("M{0},{1} h-14 M{2},{1} h14 M{3},{4} v-14 M{3},{5} v14", cx - 72, cy, cx + 72, cx, cy - 72, cy + 72)), Stroke = mark, StrokeThickness = 2 });
        c.Children.Add(new Drawn { Data = Geometry.Parse(Heli), Fill = Col("#D8101113"), RenderTransform = new TransformGroup { Children = { new ScaleTransform(1.25, 1.25), new RotateTransform(-6), new TranslateTransform(cx - 60, cy - 14) } } });
    }
    const string Heli = "M2,7 H78 V8.4 H42 V11 C50,11 56,13 60,17 C63,20 62,24 57,25 H36 C31,25 28,22 25,18 L4,14.5 L1,7.5 L4,7.5 L7,12 L27,12.5 C30,11.5 34,11 38,11 V8.4 H2 Z M34,25 L32,29 H28 V30.4 H60 V29 H55 L54,25 H52.5 L53.5,29 H33.6 L35.6,25 Z M44,14 H50 C54,14.5 57,17 58,19.5 H46 Z";

#if TEST
    // pictures of all pages for checking the design
    static void Shot(SetupWindow s, string file)
    {
        s.w.UpdateLayout();
        FrameworkElement r = (FrameworkElement)s.w.Content;
        RenderTargetBitmap b = new RenderTargetBitmap((int)(r.ActualWidth * 1.5), (int)(r.ActualHeight * 1.5), 144, 144, PixelFormats.Pbgra32);
        b.Render(r);
        PngBitmapEncoder p = new PngBitmapEncoder();
        p.Frames.Add(BitmapFrame.Create(b));
        using (FileStream f = File.Create(file)) p.Save(f);
    }
    static void Wait(SetupWindow s, int ms)
    {
        DateTime end = DateTime.Now.AddMilliseconds(ms);
        while (DateTime.Now < end || s.busy)
        {
            DispatcherFrame f = new DispatcherFrame();
            s.w.Dispatcher.BeginInvoke(DispatcherPriority.Background, (Action)delegate { f.Continue = false; });
            Dispatcher.PushFrame(f);
            Thread.Sleep(5);
        }
    }
    void Switch(string panel, bool on)
    {
        CheckBox c = Get<StackPanel>(panel).Children.OfType<CheckBox>().First();
        c.IsChecked = on;
        c.RaiseEvent(new RoutedEventArgs(ButtonBase.ClickEvent));
    }
    void Click(string name) { Get<Button>(name).RaiseEvent(new RoutedEventArgs(ButtonBase.ClickEvent)); }
    public static void Shots(string path, bool noReg, string dir)
    {
        SetupWindow s = new SetupWindow(path, noReg);
        s.w.WindowStartupLocation = WindowStartupLocation.Manual;
        s.w.Left = -6000;
        s.w.ShowInTaskbar = false;
        s.w.Show();
        if (dir == "switches-off")
        {
            s.Switch("Opts", false); s.Click("Go"); Wait(s, 200);
            s.Click("Back"); s.Click("Look"); Wait(s, 200);
            s.w.Close();
            return;
        }
        if (dir == "remove-all")
        {
            s.Click("Remove"); s.Switch("Lines", false); s.Click("Finish"); Wait(s, 200);
            s.w.Close();
            return;
        }
        foreach (bool g in new[] { true, false })
        {
            string l = g ? "_de.png" : "_en.png";
            s.Get<RadioButton>(g ? "LangDe" : "LangEn").IsChecked = true;
            string show = Environment.GetEnvironmentVariable("SHOW_PATH");
            if (show != null) s.Get<TextBlock>("Folder").Text = show;
            Wait(s, 300);
            Shot(s, Path.Combine(dir, "1_start" + l));
            if (s.game == null || !s.Get<Button>("Go").IsEnabled) continue;
            s.Start("Install"); Shot(s, Path.Combine(dir, "2_working" + l)); Wait(s, 300); Shot(s, Path.Combine(dir, "3_done" + l));
            s.GoHome(); Wait(s, 200); Shot(s, Path.Combine(dir, "4_installed" + l));
            s.Start("Check"); Wait(s, 300); Shot(s, Path.Combine(dir, "5_check" + l));
            s.GoHome(); s.AskRemove(); Wait(s, 200); Shot(s, Path.Combine(dir, "6_remove" + l));
            s.Start("Uninstall"); Wait(s, 300); Shot(s, Path.Combine(dir, "7_removed" + l));
            s.GoHome();
        }
        s.w.Close();
    }
#endif

    public static int Open(string path, bool noReg, string shots)
    {
        Application a = new Application();
        a.DispatcherUnhandledException += (s, e) => { MessageBox.Show(e.Exception.Message, "WicFix Setup"); e.Handled = true; };
#if TEST
        if (shots != "") { a.ShutdownMode = ShutdownMode.OnExplicitShutdown; Shots(path, noReg, shots); return 0; }
#endif
        a.Run(new SetupWindow(path, noReg).w);
        return 0;
    }
}
