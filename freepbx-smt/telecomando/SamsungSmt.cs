using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Net;
using System.Net.NetworkInformation;
using System.Threading;
using System.Windows.Forms;

namespace SamsungSmt
{
    internal static class Program
    {
        [STAThread]
        private static int Main(string[] args)
        {
            L.Load();
            if (args.Length == 1 && args[0] == "--cerca")
            {
                bool limited;
                var addresses = LanDiscovery.LocalAddresses(out limited);
                Console.WriteLine(L.T("Indirizzi LAN: {0}{1}", "LAN addresses: {0}{1}"), addresses.Count, limited ? L.T(" (fino a /20 per rete)", " (up to /20 per network)") : "");
                LanDiscovery.SearchAsync(addresses, new ConsoleDiscovery(), CancellationToken.None).GetAwaiter().GetResult();
                return 0;
            }
            if (args.Length == 2 && (args[0] == "--verifica" || args[0] == "--identifica"))
            {
                try
                {
                    using (var phone = new PhoneClient(args[1], Console.ReadLine(), Console.ReadLine()))
                    {
                        if (args[0] == "--identifica")
                        {
                            Console.WriteLine(phone.Profile == null ? L.T("Modello non dichiarato", "Model not declared") : phone.Profile.Name);
                            string[] labels = phone.ReadKeyLabels();
                            if (labels != null)
                                for (int i = 0; i < labels.Length; ++i)
                                    if (!string.IsNullOrEmpty(labels[i])) Console.WriteLine("{0}: {1}", i + 1, labels[i]);
                        }
                        using (var frame = phone.ReadDisplay())
                            Console.WriteLine("LCD {0}x{1}", frame.Width, frame.Height);
                    }
                    return 0;
                }
                catch (Exception error) { Console.Error.WriteLine(error.Message); return 1; }
            }
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new RemoteWindow());
            return 0;
        }

        private sealed class ConsoleDiscovery : IProgress<DiscoveredPhone>
        {
            public void Report(DiscoveredPhone phone) { Console.WriteLine(phone); }
        }
    }

    internal sealed class PhoneProfile
    {
        public static readonly PhoneProfile Smt5220 = new PhoneProfile("SMT-i5220S", 24,
            new byte[] { 32, 33, 34, 35 },
            new[] { 48, 50, 32, 34, 36, 38, 40, 42, 44, 46, 0, 4, 8, 12, 16, 20, 24, 2, 6, 10, 14, 18, 22, 26 });
        public static readonly PhoneProfile Smt5210 = new PhoneProfile("SMT-i5210S", 14,
            new byte[] { 32, 34, 35 }, null);
        public static readonly PhoneProfile Smt5230 = new PhoneProfile("SMT-i5230", 24,
            new byte[] { 32, 33, 34, 35 }, null, 5);

        public readonly string Name;
        public readonly int ProgrammableKeys;
        public readonly byte[] SoftKeys;
        public readonly int[] LedOffsets;
        public readonly int PhysicalKeys;
        public bool HasKeyDisplay { get { return PhysicalKeys != ProgrammableKeys; } }

        private PhoneProfile(string name, int programmableKeys, byte[] softKeys, int[] ledOffsets, int physicalKeys = 0)
        {
            Name = name;
            ProgrammableKeys = programmableKeys;
            SoftKeys = softKeys;
            LedOffsets = ledOffsets;
            PhysicalKeys = physicalKeys == 0 ? programmableKeys : physicalKeys;
        }

        public override string ToString() { return Name; }
    }

    internal sealed class DisplaySample : IDisposable
    {
        public readonly Bitmap Screen;
        public readonly Bitmap KeyScreen;
        public readonly byte[] Leds;
        public readonly byte[] Jog;
        public readonly PhoneProfile Profile;
        public readonly string[] KeyLabels;

        public DisplaySample(Bitmap screen, byte[] leds, byte[] jog, PhoneProfile profile, string[] keyLabels, Bitmap keyScreen)
        {
            Screen = screen;
            Leds = leds;
            Jog = jog;
            Profile = profile;
            KeyLabels = keyLabels;
            KeyScreen = keyScreen;
        }

        public void Dispose()
        {
            Screen.Dispose();
            if (KeyScreen != null) KeyScreen.Dispose();
        }
    }

    internal sealed class RemoteSession
    {
        private const int IdleFrameDelay = 95;
        private const int KeysPerFrame = 6;
        private readonly BlockingCollection<byte> buttons = new BlockingCollection<byte>(24);
        private readonly CancellationTokenSource stop = new CancellationTokenSource();
        private readonly object gate = new object();
        private DisplaySample pending;
        public volatile bool Finished;
        public volatile string Status = L.T("Connessione…", "Connecting…");

        public RemoteSession(string address, string user, string password, PhoneProfile selectedProfile)
        {
            new Thread(() => Work(address, user, password, selectedProfile)) { IsBackground = true }.Start();
        }

        public void Press(byte code)
        {
            if (!Finished && !stop.IsCancellationRequested && !buttons.TryAdd(code))
                Status = L.T("Attendi che il telefono completi i comandi in coda.", "Wait for the phone to finish the queued commands.");
        }

        public void Stop()
        {
            stop.Cancel();
            lock (gate)
            {
                if (pending != null) pending.Dispose();
                pending = null;
            }
        }

        public DisplaySample TakeSample()
        {
            lock (gate)
            {
                DisplaySample sample = pending;
                pending = null;
                return sample;
            }
        }

        private void Work(string address, string user, string password, PhoneProfile selectedProfile)
        {
            Bitmap keyScreen = null;
            try
            {
                using (var phone = new PhoneClient(address, user, password))
                {
                    Status = L.T("Connesso · ", "Connected · ") + address;
                    byte[] jog = null, leds = null;
                    string[] keyLabels = null;
                    var clock = Stopwatch.StartNew();
                    long nextJog = 0, nextLeds = 0, nextLabels = 0;
                    PhoneProfile profile = phone.Profile ?? selectedProfile;
                    long nextKeyDisplay = phone.Profile != null && phone.Profile.HasKeyDisplay ? 0 : long.MaxValue;
                    if (profile == null || profile.LedOffsets == null) nextLeds = long.MaxValue;
                    if (phone.Profile == null) nextLabels = long.MaxValue;
                    int missed = 0;
                    while (!stop.IsCancellationRequested)
                    {
                        byte button;
                        if (!buttons.TryTake(out button, IdleFrameDelay, stop.Token))
                        {
                            long now = clock.ElapsedMilliseconds;
                            // Keep periodic status reads off the path from a key press to the LCD.
                            if (nextKeyDisplay <= now && nextKeyDisplay <= nextJog && nextKeyDisplay <= nextLabels)
                            {
                                nextKeyDisplay = now + 650;
                                try
                                {
                                    Bitmap frame = phone.ReadKeyDisplay();
                                    if (keyScreen != null) keyScreen.Dispose();
                                    keyScreen = frame;
                                }
                                catch (CommandRejected) { nextKeyDisplay = long.MaxValue; }
                            }
                            else if (nextLeds <= now && nextLeds <= nextJog && nextLeds <= nextLabels)
                            {
                                nextLeds = now + 280;
                                try { leds = phone.ReadLeds(); }
                                catch (CommandRejected) { nextLeds = long.MaxValue; }
                            }
                            else if (nextJog <= now && nextJog <= nextLabels)
                            {
                                nextJog = now + 800;
                                try { jog = phone.ReadJog(); }
                                catch (CommandRejected) { nextJog = long.MaxValue; }
                            }
                            else if (nextLabels <= now)
                            {
                                nextLabels = now + 2600;
                                try { keyLabels = phone.ReadKeyLabels(); }
                                catch (CommandRejected) { nextLabels = long.MaxValue; }
                            }
                            // A key may have arrived while the status request was in flight.
                            if (!buttons.TryTake(out button)) button = byte.MaxValue;
                        }
                        for (int sent = 0; button != byte.MaxValue && sent < KeysPerFrame; sent++)
                        {
                            stop.Token.ThrowIfCancellationRequested();
                            try { phone.Press(button); }
                            catch (CommandRejected) { Status = L.T("Il telefono non ha completato il comando.", "The phone did not complete the command."); }
                            if (sent + 1 == KeysPerFrame || !buttons.TryTake(out button)) break;
                        }
                        stop.Token.ThrowIfCancellationRequested();
                        try
                        {
                            var sample = new DisplaySample(phone.ReadDisplay(), leds, jog, phone.Profile, keyLabels,
                                keyScreen == null ? null : (Bitmap)keyScreen.Clone());
                            lock (gate)
                            {
                                if (pending != null) pending.Dispose();
                                if (stop.IsCancellationRequested) sample.Dispose();
                                else pending = sample;
                            }
                            missed = 0;
                        }
                        catch (CommandRejected)
                        {
                            if (++missed == 3) throw new IOException(L.T("Il telefono non ha inviato il display.", "The phone did not send the display."));
                        }
                    }
                }
            }
            catch (OperationCanceledException) { }
            catch (Exception error)
            {
                if (!stop.IsCancellationRequested) Status = error.Message;
            }
            finally
            {
                if (keyScreen != null) keyScreen.Dispose();
                if (stop.IsCancellationRequested) Status = L.T("Disconnesso", "Disconnected");
                Finished = true;
            }
        }
    }

    internal sealed class RemoteWindow : Form
    {
        private const string InitialWebCredential = "admin";
        private readonly TextBox address = new TextBox();
        private readonly TextBox user = new TextBox { Text = InitialWebCredential };
        private readonly TextBox password = new TextBox { Text = InitialWebCredential, UseSystemPasswordChar = true, MaxLength = 64 };
        private readonly ToolTip credentialsHint = new ToolTip();
        private readonly ComboBox model = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList };
        private readonly ComboBox found = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, Enabled = false, Sorted = true };
        private readonly Button scan = new Button { Text = L.T("Cerca telefoni", "Find phones"), AutoSize = true };
        private readonly Button connect = new Button { Text = L.T("Connetti", "Connect"), AutoSize = true };
        private readonly ToolStripStatusLabel status = new ToolStripStatusLabel(L.T("Disconnesso", "Disconnected"));
        private readonly PhoneView phone = new PhoneView { Dock = DockStyle.Fill };
        private readonly System.Windows.Forms.Timer redraw = new System.Windows.Forms.Timer { Interval = 33 };
        private RemoteSession session;
        private CancellationTokenSource search;
        private FirmwareWindow firmware;
        private PhoneLogsWindow logs;

        // La lingua si applica riaprendo il telecomando: le finestre leggono i testi quando vengono create.
        private void ChangeLanguage(ComboBox language)
        {
            bool english = language.SelectedIndex == 1;
            if (english == L.English) return;
            try { L.Save(english); }
            catch (Exception error) { MessageBox.Show(this, error.Message, Text); return; }
            var answer = MessageBox.Show(this, english ? "Restart the remote control now to switch to English?"
                : "Riavviare ora il telecomando per passare all’italiano?", Text, MessageBoxButtons.YesNo);
            if (answer == DialogResult.Yes) Application.Restart();
        }

        public RemoteWindow()
        {
            Text = L.T("Samsung SMT · Telecomando", "Samsung SMT · Remote control");
            Icon = System.Drawing.Icon.ExtractAssociatedIcon(Application.ExecutablePath);
            Font = new Font("Segoe UI", 9F);
            AutoScaleMode = AutoScaleMode.Dpi;
            BackColor = Color.FromArgb(232, 236, 236);
            ClientSize = new Size(884, 666);
            MinimumSize = new Size(445, 415);
            StartPosition = FormStartPosition.CenterScreen;

            model.Items.AddRange(new object[] { PhoneProfile.Smt5220, PhoneProfile.Smt5210, PhoneProfile.Smt5230 });
            model.SelectedIndex = 0;
            var discovery = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 5,
                Margin = new Padding(12, 9, 12, 2) };
            discovery.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));
            discovery.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100F));
            discovery.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));
            discovery.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));
            found.AccessibleName = L.T("Telefoni trovati", "Phones found");
            found.Dock = DockStyle.Fill;
            discovery.Controls.Add(new Label { Text = L.T("Telefoni in rete", "Phones on network"), AutoSize = true, Anchor = AnchorStyles.Left }, 0, 0);
            discovery.Controls.Add(found, 1, 0);
            discovery.Controls.Add(scan, 2, 0);
            var firmwareButton = new Button { Text = L.T("Server firmware", "Firmware server"), AutoSize = true };
            discovery.Controls.Add(firmwareButton, 3, 0);
            discovery.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));
            var logsButton = new Button { Text = L.T("Log telefono", "Phone log"), AutoSize = true };
            discovery.Controls.Add(logsButton, 4, 0);
            var language = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, Width = 82,
                Anchor = AnchorStyles.Left, AccessibleName = "Lingua / Language" };
            language.Items.AddRange(new object[] { "Italiano", "English" });
            language.SelectedIndex = L.English ? 1 : 0;
            discovery.ColumnCount = 6;
            discovery.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));
            discovery.Controls.Add(language, 5, 0);
            language.SelectedIndexChanged += (sender, args) => ChangeLanguage(language);

            var connection = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 5,
                RowCount = 2, Margin = new Padding(12, 0, 12, 6) };
            connection.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 28F));
            connection.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 26F));
            connection.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 17F));
            connection.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 29F));
            connection.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));
            connection.RowStyles.Add(new RowStyle(SizeType.AutoSize));
            connection.RowStyles.Add(new RowStyle(SizeType.AutoSize));
            AddField(connection, 0, L.T("Modello", "Model"), model);
            AddField(connection, 1, L.T("IP telefono", "Phone IP"), address);
            AddField(connection, 2, L.T("Utente", "User"), user);
            AddField(connection, 3, L.T("Password web", "Web password"), password);
            credentialsHint.SetToolTip(password, L.T("Password web iniziale P21: admin. Se l’hai cambiata, inserisci quella attuale.", "Initial web password: admin. If you changed it, enter the current one."));
            connection.Controls.Add(connect, 4, 1);

            var footer = new StatusStrip { Dock = DockStyle.Fill, SizingGrip = true, Margin = Padding.Empty };
            footer.Items.Add(status);
            var layout = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 1, RowCount = 4 };
            layout.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100F));
            layout.RowStyles.Add(new RowStyle(SizeType.Absolute, 41F));
            layout.RowStyles.Add(new RowStyle(SizeType.Absolute, 49F));
            layout.RowStyles.Add(new RowStyle(SizeType.Percent, 100F));
            layout.RowStyles.Add(new RowStyle(SizeType.AutoSize));
            layout.Controls.Add(discovery, 0, 0);
            layout.Controls.Add(connection, 0, 1);
            layout.Controls.Add(phone, 0, 2);
            layout.Controls.Add(footer, 0, 3);
            Controls.Add(layout);

            connect.Click += (sender, args) => ToggleConnection();
            scan.Click += (sender, args) => ToggleSearch();
            firmwareButton.Click += (sender, args) =>
            {
                if (firmware == null || firmware.IsDisposed) firmware = new FirmwareWindow();
                if (!firmware.Visible) firmware.Show(this);
                firmware.Activate();
            };
            logsButton.Click += (sender, args) =>
            {
                if (logs == null || logs.IsDisposed)
                {
                    logs = new PhoneLogsWindow(address.Text.Trim());
                    logs.Show(this);
                }
                logs.Activate();
            };
            found.SelectedIndexChanged += (sender, args) =>
            {
                var selected = found.SelectedItem as DiscoveredPhone;
                if (selected == null) return;
                address.Text = selected.Address.ToString();
                if (selected.Profile != null) model.SelectedItem = selected.Profile;
            };
            address.TextChanged += (sender, args) =>
            {
                var selected = found.SelectedItem as DiscoveredPhone;
                if (selected != null && selected.Address.ToString() != address.Text)
                    found.SelectedIndex = -1;
            };
            password.KeyDown += (sender, args) =>
            {
                if (args.KeyCode != Keys.Enter) return;
                args.SuppressKeyPress = true;
                if (session == null) ToggleConnection();
            };
            model.SelectedIndexChanged += (sender, args) => phone.SetProfile((PhoneProfile)model.SelectedItem);
            phone.KeySent += code => { if (session != null) session.Press(code); };
            redraw.Tick += (sender, args) => RefreshSession();
            redraw.Start();
        }

        private static void AddField(TableLayoutPanel row, int column, string label, Control field)
        {
            row.Controls.Add(new Label { Text = label, AutoSize = true, Margin = new Padding(3, 2, 3, 0) }, column, 0);
            field.AccessibleName = label;
            field.Dock = DockStyle.Fill;
            row.Controls.Add(field, column, 1);
        }

        private async void ToggleSearch()
        {
            if (search != null)
            {
                search.Cancel();
                scan.Enabled = false;
                return;
            }
            bool limited;
            List<IPAddress> targets;
            try { targets = LanDiscovery.LocalAddresses(out limited); }
            catch (NetworkInformationException)
            {
                status.Text = L.T("Impossibile leggere le reti IPv4 di questo PC.", "Cannot read this PC’s IPv4 networks.");
                return;
            }
            if (targets.Count == 0)
            {
                status.Text = L.T("Nessuna rete IPv4 locale attiva. Puoi inserire l’IP del telefono.", "No active local IPv4 network. You can enter the phone’s IP.");
                return;
            }

            var current = new CancellationTokenSource();
            search = current;
            scan.Text = L.T("Annulla ricerca", "Cancel search");
            connect.Enabled = false;
            found.Items.Clear();
            found.Enabled = false;
            string scope = limited ? L.T(" · fino a /20 per rete", " · up to /20 per network") : "";
            status.Text = L.T("Ricerca nella LAN · ", "Searching the LAN · ") + targets.Count + L.T(" indirizzi", " addresses") + scope;
            var progress = new Progress<DiscoveredPhone>(device =>
            {
                if (search != current || IsDisposed) return;
                found.Items.Add(device);
                found.Enabled = true;
                status.Text = L.T("Ricerca nella LAN · trovati ", "Searching the LAN · found ") + found.Items.Count + scope;
            });
            try
            {
                await LanDiscovery.SearchAsync(targets, progress, current.Token);
                if (IsDisposed) return;
                int count = found.Items.Count;
                status.Text = (current.IsCancellationRequested ? L.T("Ricerca interrotta · ", "Search stopped · ") : "") +
                    (count == 0 ? L.T("Nessun telefono compatibile trovato", "No compatible phone found") :
                    (count == 1 ? L.T("1 telefono compatibile", "1 compatible phone") : count + L.T(" telefoni compatibili", " compatible phones")) + L.T(" · seleziona un telefono", " · select a phone")) + scope;
            }
            catch (Exception error)
            {
                if (!IsDisposed) status.Text = L.T("Ricerca non completata. ", "Search not completed. ") + error.Message;
            }
            finally
            {
                search = null;
                current.Dispose();
                if (!IsDisposed)
                {
                    scan.Text = L.T("Cerca telefoni", "Find phones");
                    scan.Enabled = true;
                    connect.Enabled = true;
                }
            }
        }

        private void ToggleConnection()
        {
            if (session != null)
            {
                session.Stop();
                status.Text = L.T("Disconnessione…", "Disconnecting…");
                return;
            }
            if (search != null) return;
            if (string.IsNullOrWhiteSpace(address.Text) || string.IsNullOrEmpty(user.Text) || password.TextLength == 0)
            {
                status.Text = L.T("Inserisci IP, utente e password del pannello web.", "Enter the IP, user and password of the web panel.");
                return;
            }
            var profile = (PhoneProfile)model.SelectedItem;
            session = new RemoteSession(address.Text.Trim(), user.Text, password.Text, profile);
            connect.Text = L.T("Disconnetti", "Disconnect");
            SetConnectionFields(false);
            status.Text = L.T("Connessione a ", "Connecting to ") + profile.Name + "…";
            phone.Focus();
        }

        private void SetConnectionFields(bool enabled)
        {
            found.Enabled = enabled && found.Items.Count > 0;
            scan.Enabled = enabled;
            address.Enabled = enabled;
            model.Enabled = enabled;
            user.Enabled = enabled;
            password.Enabled = enabled;
        }

        private void RefreshSession()
        {
            if (session == null) return;
            status.Text = session.Status;
            var sample = session.TakeSample();
            if (sample != null)
            {
                if (sample.Profile != null && model.SelectedItem != sample.Profile) model.SelectedItem = sample.Profile;
                phone.SetDisplay(sample);
            }
            if (session.Finished)
            {
                session.Stop();
                session = null;
                connect.Text = L.T("Connetti", "Connect");
                SetConnectionFields(true);
                phone.SetDisplay(null);
            }
        }

        protected override void OnFormClosing(FormClosingEventArgs e)
        {
            if (e.CloseReason == CloseReason.UserClosing && firmware != null && !firmware.IsDisposed && !firmware.PrepareToClose())
                e.Cancel = true;
            base.OnFormClosing(e);
        }

        protected override void OnFormClosed(FormClosedEventArgs e)
        {
            redraw.Stop();
            redraw.Dispose();
            credentialsHint.Dispose();
            if (session != null) session.Stop();
            if (search != null) search.Cancel();
            phone.SetDisplay(null);
            base.OnFormClosed(e);
        }
    }

    internal sealed class PhoneView : Control
    {
        private const float BodyWidth = 762F, BodyHeight = 510F;
        private struct Hit { public RectangleF Region; public byte Code; public string Hint; }
        private readonly List<Hit> controls = new List<Hit>();
        private readonly Font label = new Font("Segoe UI", 12F, FontStyle.Bold, GraphicsUnit.Pixel);
        private readonly Font keyLabel = new Font("Segoe UI", 10F, FontStyle.Bold, GraphicsUnit.Pixel);
        private readonly Font keyNumber = new Font("Segoe UI", 9F, FontStyle.Regular, GraphicsUnit.Pixel);
        private readonly Font title = new Font("Segoe UI", 16F, FontStyle.Bold, GraphicsUnit.Pixel);
        private readonly StringFormat centered = new StringFormat { Alignment = StringAlignment.Center,
            LineAlignment = StringAlignment.Center, FormatFlags = StringFormatFlags.NoWrap };
        private readonly StringFormat keyCaption = new StringFormat { LineAlignment = StringAlignment.Center,
            Trimming = StringTrimming.EllipsisCharacter };
        private readonly ToolTip keyTip = new ToolTip { InitialDelay = 350 };
        private string currentHint;
        private static readonly Color[] LampColors = { Color.FromArgb(51, 59, 61), Color.FromArgb(92, 219, 145), Color.FromArgb(250, 92, 80), Color.FromArgb(242, 183, 78) };
        private DisplaySample display;
        private PhoneProfile profile = PhoneProfile.Smt5220;
        private float scale = 1, left, top;
        public event Action<byte> KeySent;

        public PhoneView()
        {
            SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint |
                     ControlStyles.OptimizedDoubleBuffer | ControlStyles.Selectable | ControlStyles.ResizeRedraw, true);
            AccessibleName = L.T("Pannello del telefono", "Phone panel");
            TabStop = true;
        }

        public void SetProfile(PhoneProfile selected)
        {
            if (selected == null) return;
            profile = selected;
            Invalidate();
        }

        public void SetDisplay(DisplaySample sample)
        {
            if (display != null) display.Dispose();
            display = sample;
            Invalidate();
        }

        private static Color C(string value) { return ColorTranslator.FromHtml(value); }

        private static void Rounded(Graphics g, float x, float y, float w, float h, float radius, Color fill)
        {
            using (var path = new GraphicsPath())
            using (var brush = new SolidBrush(fill))
            {
                float d = radius * 2;
                path.AddArc(x, y, d, d, 180, 90);
                path.AddArc(x + w - d, y, d, d, 270, 90);
                path.AddArc(x + w - d, y + h - d, d, d, 0, 90);
                path.AddArc(x, y + h - d, d, d, 90, 90);
                path.CloseFigure();
                g.FillPath(brush, path);
            }
        }

        private void Button(Graphics g, int x, int y, int w, int h, string name, int code, string hint = null)
        {
            Rounded(g, x, y, w, h, 5, C(code >= 0 ? "#373b3d" : "#2b2e31"));
            using (var brush = new SolidBrush(C(code >= 0 ? "#edf1f0" : "#87918f")))
                g.DrawString(name, label, brush, new RectangleF(x, y, w, h), centered);
            if (code >= 0) controls.Add(new Hit { Region = new RectangleF(x, y, w, h), Code = (byte)code, Hint = hint });
        }

        protected override void OnPaint(PaintEventArgs e)
        {
            base.OnPaint(e);
            var g = e.Graphics;
            g.Clear(C("#e8ecec"));
            if (Width <= 0 || Height <= 0) return;
            scale = Math.Min(Width / BodyWidth, Height / BodyHeight);
            left = (Width - BodyWidth * scale) / 2 - 12 * scale;
            top = (Height - BodyHeight * scale) / 2 - 5 * scale;
            g.TranslateTransform(left, top);
            g.ScaleTransform(scale, scale);
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.TextRenderingHint = System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
            controls.Clear();
            Rounded(g, 27, 24, 736, 482, 34, C("#c2cac9"));
            Rounded(g, 22, 16, 736, 482, 32, C("#25292b"));
            Rounded(g, 43, 42, 131, 438, 22, C("#1c2021"));
            Rounded(g, 62, 57, 91, 410, 28, C("#3a3f41"));
            Rounded(g, 59, 58, 97, 95, 31, C("#414749"));
            Rounded(g, 59, 366, 97, 99, 31, C("#414749"));
            Button(g, 63, 180, 90, 22, L.T("Solleva", "Off-hook"), 8);
            Button(g, 63, 210, 90, 22, L.T("Aggancia", "On-hook"), 7);
            using (var brush = new SolidBrush(C("#c6d0cc")))
                g.DrawString(profile.Name, title, brush, 198, 39);

            Rounded(g, 195, 66, 308, 157, 15, C("#181c1d"));
            Rounded(g, 208, 75, 282, 139, 9, C("#bfd4b2"));
            if (display != null)
            {
                g.InterpolationMode = InterpolationMode.NearestNeighbor;
                g.PixelOffsetMode = PixelOffsetMode.Half;
                g.DrawImage(display.Screen, new Rectangle(221, 80, 256, 128));
            }
            int softWidth = 280 / profile.SoftKeys.Length;
            for (int i = 0; i < profile.SoftKeys.Length; i++)
                Button(g, 209 + i * softWidth, 230, softWidth - 7, 22, "F" + (i + 1), profile.SoftKeys[i]);
            string[] functions = { L.T("Rubrica", "Directory"), L.T("Messaggi", "Message"), L.T("Servizi", "Service"), L.T("Conferenza", "Conference"), L.T("Trasferisci", "Transfer"), L.T("Attesa", "Hold") };
            int[] codes = { 36, -1, 35, 3, 4, 1 };
            for (int i = 0; i < functions.Length; i++) Button(g, 201, 278 + i * 28, 91, 22, functions[i], codes[i]);
            const string digits = "123456789*0#";
            for (int i = 0; i < digits.Length; i++)
            {
                char digit = digits[i];
                int code = digit == '*' ? 19 : digit == '#' ? 20 : 9 + digit - '0';
                Button(g, 313 + i % 3 * 48, 293 + i / 3 * 35, 41, 28, digit.ToString(), code);
            }
            Button(g, 200, 453, 42, 24, "−", 26);
            Button(g, 246, 453, 42, 24, "+", 27);
            Button(g, 305, 441, 51, 24, "Mute", 2);
            Button(g, 359, 441, 51, 24, L.T("Cuffia", "Headset"), 5);
            Button(g, 415, 441, 58, 24, L.T("Vivavoce", "Speaker"), 0);
            Button(g, 486, 279, 22, 21, "▲", 21);
            Button(g, 463, 303, 22, 21, "◀", 23);
            Button(g, 486, 303, 22, 21, "OK", 25);
            Button(g, 509, 303, 22, 21, "▶", 24);
            Button(g, 486, 327, 22, 21, "▼", 22);

            Rounded(g, 470, 364, 70, 56, 23, C("#16191a"));
            byte[] jog = display == null ? null : display.Jog;
            int[] positions = { 1, 0, 2 };
            string[] positionsLabels = { "↶", "•", "↷" };
            for (int i = 0; i < positions.Length; i++)
            {
                int x = 475 + i * 20;
                bool selected = jog != null && jog[0] == positions[i];
                using (var brush = new SolidBrush(C(selected ? "#a8d88d" : "#606969")))
                    g.FillEllipse(brush, x + 6, 369, 6, 6);
                Button(g, x, 377, 19, 22, positionsLabels[i], jog != null && jog[1] == 1 ? 28 + positions[i] : -1);
            }
            Button(g, 474, 400, 62, 17, L.T("Fisica", "Physical"), jog != null && jog[1] == 1 ? 31 : -1);

            int count = profile.PhysicalKeys;
            if (profile.HasKeyDisplay)
            {
                Rounded(g, 554, 146, 182, 157, 10, C("#303538"));
                Rounded(g, 565, 158, 160, 80, 5, C("#bfd4b2"));
                if (display != null && display.KeyScreen != null)
                    g.DrawImage(display.KeyScreen, new Rectangle(565, 158, 160, 80));
                for (int i = 0; i < count; i++)
                    Button(g, 565 + i * 32, 249, 28, 27, (i + 1).ToString(), 64 + i);
                return;
            }
            int rows = count / 2;
            int keyAreaHeight = rows * 31 + 34;
            int keyAreaTop = (516 - keyAreaHeight) / 2;
            Rounded(g, 558, keyAreaTop, 179, keyAreaHeight, 10, C("#303538"));
            for (int i = 0; i < count; i++)
            {
                int x = 571 + i / rows * 82, y = keyAreaTop + 20 + i % rows * 31;
                string number = (i + 1).ToString();
                string assigned = display == null || display.KeyLabels == null || i >= display.KeyLabels.Length
                    ? null : display.KeyLabels[i];
                if (string.IsNullOrEmpty(assigned)) Button(g, x, y, 76, 24, number, 64 + i);
                else
                {
                    Button(g, x, y, 76, 24, "", 64 + i, number + " · " + assigned);
                    using (var ink = new SolidBrush(C("#edf1f0")))
                    using (var indexInk = new SolidBrush(C("#aec0bd")))
                    {
                        g.DrawString(number, keyNumber, indexInk, new RectangleF(x + 2, y, 13, 24), keyCaption);
                        g.DrawString(assigned, keyLabel, ink, new RectangleF(x + 15, y, 49, 24), keyCaption);
                    }
                }
                Color lamp = C("#606969");
                if (profile.LedOffsets != null && display != null && display.Leds != null)
                {
                    int index = profile.LedOffsets[i];
                    lamp = LampColors[(display.Leds[index] != 0 ? 2 : 0) + (display.Leds[index + 1] != 0 ? 1 : 0)];
                }
                using (var brush = new SolidBrush(lamp)) g.FillEllipse(brush, x + 65, y + 8, 7, 7);
            }
        }

        protected override void OnMouseMove(MouseEventArgs e)
        {
            base.OnMouseMove(e);
            float x = (e.X - left) / scale, y = (e.Y - top) / scale;
            string hint = null;
            foreach (var hit in controls)
                if (hit.Region.Contains(x, y)) { hint = hit.Hint; break; }
            if (hint == currentHint) return;
            currentHint = hint;
            keyTip.SetToolTip(this, hint);
        }

        protected override void OnMouseDown(MouseEventArgs e)
        {
            base.OnMouseDown(e);
            Focus();
            if (e.Button != MouseButtons.Left) return;
            float x = (e.X - left) / scale, y = (e.Y - top) / scale;
            foreach (var hit in controls)
                if (hit.Region.Contains(x, y)) { Send(hit.Code); break; }
        }

        protected override bool ProcessCmdKey(ref Message message, Keys keyData)
        {
            if ((keyData & (Keys.Control | Keys.Alt)) != 0) return base.ProcessCmdKey(ref message, keyData);
            Keys key = keyData & Keys.KeyCode;
            int code = -1;
            if (key >= Keys.D0 && key <= Keys.D9)
            {
                if ((keyData & Keys.Shift) == 0) code = 9 + key - Keys.D0;
                else if (key == Keys.D3) code = 20;
                else if (key == Keys.D8) code = 19;
            }
            else if (key >= Keys.NumPad0 && key <= Keys.NumPad9) code = 9 + key - Keys.NumPad0;
            else if (key >= Keys.F1 && key <= Keys.F4)
            {
                int index = key - Keys.F1;
                if (index < profile.SoftKeys.Length) code = profile.SoftKeys[index];
            }
            else switch (key)
            {
                case Keys.Multiply: code = 19; break;
                case Keys.Up: code = 21; break;
                case Keys.Down: code = 22; break;
                case Keys.Left: code = 23; break;
                case Keys.Right: code = 24; break;
                case Keys.Enter: code = 25; break;
            }
            if (code < 0) return base.ProcessCmdKey(ref message, keyData);
            Send((byte)code);
            return true;
        }

        private void Send(byte code)
        {
            var notify = KeySent;
            if (notify != null) notify(code);
        }

        protected override void Dispose(bool disposing)
        {
            if (disposing)
            {
                if (display != null) display.Dispose();
                label.Dispose();
                keyLabel.Dispose();
                keyNumber.Dispose();
                title.Dispose();
                centered.Dispose();
                keyCaption.Dispose();
                keyTip.Dispose();
            }
            base.Dispose(disposing);
        }
    }
}
