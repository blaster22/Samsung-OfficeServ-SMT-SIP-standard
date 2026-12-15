using System;
using System.Collections.Concurrent;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Text;
using System.Windows.Forms;
using System.Xml.Linq;

namespace SamsungSmt
{
    internal sealed class FirmwareWindow : Form
    {
        private const int DefaultHttpPort = 80;
        private sealed class AdapterAddress
        {
            public readonly string Name;
            public readonly IPAddress Address, Mask;
            public AdapterAddress(string name, IPAddress address, IPAddress mask)
            {
                Name = name;
                Address = address;
                Mask = mask;
            }
            public override string ToString() { return Address + " · " + Name; }
        }

        private readonly ComboBox network = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, Width = 260 };
        private readonly ComboBox firmware = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, Width = 288 };
        private readonly NumericUpDown httpPort = new NumericUpDown { Minimum = 1, Maximum = 65535, Value = DefaultHttpPort, Width = 76 };
        private readonly CheckBox boot = new CheckBox { Text = L.T("Offri aggiornamento all’avvio (sec_boot.xml)", "Offer upgrade at boot (sec_boot.xml)"), AutoSize = true };
        private readonly CheckBox experimental = new CheckBox { Text = L.T("Includi SMT-i5230 sperimentale all’avvio", "Include experimental SMT-i5230 at boot"), AutoSize = true, Enabled = false };
        private readonly TextBox aliasAddress = new TextBox { Width = 104, MaxLength = 15, AccessibleName = L.T("IP del 5220S con nome RFU legacy", "5220S IP with legacy RFU name") };
        private readonly Button start = new Button { Text = L.T("Avvia server", "Start server"), AutoSize = true };
        private readonly Button refresh = new Button { Text = L.T("Aggiorna IP", "Refresh IP"), AutoSize = true };
        private readonly Button open = new Button { Text = L.T("Apri catalogo", "Open catalogue"), AutoSize = true, Enabled = false };
        private readonly Button copy = new Button { Text = L.T("Copia DHCP 43", "Copy DHCP 43"), AutoSize = true, Enabled = false };
        private readonly Button openLog = new Button { Text = L.T("Apri log", "Open log"), AutoSize = true, Enabled = false };
        private readonly Label status = new Label { Text = L.T("Server fermo", "Server stopped"), AutoSize = true, Dock = DockStyle.Fill };
        private readonly TextBox logView = new TextBox { Multiline = true, ReadOnly = true, ScrollBars = ScrollBars.Both,
            WordWrap = false, Dock = DockStyle.Fill, Font = new Font("Consolas", 9F) };
        private readonly ListView models = new ListView { View = View.Details, FullRowSelect = true, Dock = DockStyle.Fill, Height = 108 };
        private readonly Timer timer = new Timer { Interval = 200 };
        private readonly ConcurrentQueue<string> queue = new ConcurrentQueue<string>();
        private readonly object logGate = new object();
        private readonly string folder = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "SamsungSMT");
        private string logPath;
        private FirmwareCatalogue catalogue, ported;
        private FirmwareServer server;

        public FirmwareWindow()
        {
            Text = L.T("Samsung SMT · Server firmware", "Samsung SMT · Firmware server");
            Icon = System.Drawing.Icon.ExtractAssociatedIcon(Application.ExecutablePath);
            Font = new Font("Segoe UI", 9F);
            StartPosition = FormStartPosition.CenterParent;
            MinimumSize = new Size(640, 430);
            ClientSize = new Size(820, 595);
            var layout = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 1, RowCount = 9, Padding = new Padding(12) };
            for (int i = 0; i < 8; i++) layout.RowStyles.Add(new RowStyle(SizeType.AutoSize));
            layout.RowStyles.Add(new RowStyle(SizeType.Percent, 100F));
            Controls.Add(layout);
            var endpoint = Flow(new Label { Text = L.T("IPv4 del PC", "PC IPv4"), AutoSize = true, Margin = new Padding(3, 8, 3, 3) }, network, refresh,
                new Label { Text = L.T("Porta HTTP", "HTTP port"), AutoSize = true, Margin = new Padding(12, 8, 3, 3) }, httpPort);
            network.AccessibleName = L.T("IPv4 del PC nella rete dei telefoni", "PC IPv4 on the phones’ network");
            httpPort.AccessibleName = L.T("Porta HTTP", "HTTP port");
            layout.Controls.Add(endpoint, 0, 0);
            firmware.AccessibleName = L.T("Firmware da servire", "Firmware to serve");
            firmware.Items.Add(L.T("Firmware del progetto ", "Project firmware ") + FirmwareCatalogue.Release);
            foreach (string model in FirmwareCatalogue.FactoryModels) firmware.Items.Add(L.T("Samsung di fabbrica · ", "Samsung factory · ") + model);
            layout.Controls.Add(Flow(new Label { Text = L.T("Firmware da servire", "Firmware to serve"), AutoSize = true, Margin = new Padding(3, 8, 3, 3) }, firmware), 0, 1);
            layout.Controls.Add(Flow(boot, experimental), 0, 2);
            layout.Controls.Add(Flow(new Label { Text = L.T("IP del 5220S con nome RFU legacy (facoltativo)", "5220S IP with legacy RFU name (optional)"), AutoSize = true,
                Margin = new Padding(3, 7, 3, 3) }, aliasAddress), 0, 3);
            layout.Controls.Add(Flow(start, open, copy, openLog), 0, 4);
            layout.Controls.Add(status, 0, 5);
            models.Columns.Add(L.T("Modello", "Model"), 130);
            models.Columns.Add(L.T("Versione RFU", "RFU version"), 155);
            models.Columns.Add(L.T("Percorso HTTP", "HTTP path"), 190);
            models.Columns.Add(L.T("Stato pacchetto", "Package status"), 200);
            layout.Controls.Add(models, 0, 6);
            layout.Controls.Add(new Label { Text = L.T("Log trasferimenti", "Transfer log"), AutoSize = true }, 0, 7);
            logView.AccessibleName = L.T("Log trasferimenti firmware", "Firmware transfer log");
            layout.Controls.Add(logView, 0, 8);

            LoadSettings();
            refresh.Click += (sender, args) =>
            {
                var selected = network.SelectedItem as AdapterAddress;
                try { RefreshNetworks(selected == null ? null : selected.Address.ToString()); }
                catch (NetworkInformationException error) { WriteLog(L.T("Interfacce di rete non lette · ", "Network interfaces not read · ") + error.Message); }
            };
            start.Click += (sender, args) => ToggleServer();
            firmware.SelectedIndexChanged += (sender, args) => LoadCatalogue();
            boot.CheckedChanged += (sender, args) => UpdateControls();
            open.Click += (sender, args) => Open(Url());
            openLog.Click += (sender, args) => Open(logPath);
            copy.Click += (sender, args) => Clipboard.SetText("sec,tftp://" + ((AdapterAddress)network.SelectedItem).Address + "/profiles");
            timer.Tick += (sender, args) => RefreshLog();
            timer.Start();
            firmware.SelectedIndex = 0;
        }

        private void LoadCatalogue()
        {
            models.Items.Clear();
            catalogue = null;
            try
            {
                if (firmware.SelectedIndex == 0)
                    catalogue = ported ?? (ported = new FirmwareCatalogue());
                else
                    catalogue = FirmwareCatalogue.ForFactory(FirmwareCatalogue.FactoryModels.ElementAt(firmware.SelectedIndex - 1));
                foreach (var target in catalogue.Targets)
                {
                    string test = target.Factory ? L.T("Fabbrica · solo MAIN", "Factory · MAIN only") :
                        target.Experimental ? L.T("Sperimentale", "Experimental") : target.Model == "SMT-i5210S" ? L.T("Telefono fisico", "Tested on phone") : L.T("Verificato offline", "Checked offline");
                    models.Items.Add(new ListViewItem(new[] { target.Model, target.Version, target.Directory, test }));
                }
                UpdateControls();
            }
            catch (Exception error)
            {
                start.Enabled = false;
                status.Text = L.T("Catalogo non disponibile · ", "Catalogue not available · ") + error.Message;
            }
        }

        private static FlowLayoutPanel Flow(params Control[] controls)
        {
            var row = new FlowLayoutPanel { Dock = DockStyle.Fill, AutoSize = true, Margin = Padding.Empty };
            row.Controls.AddRange(controls);
            return row;
        }

        private void RefreshNetworks(string preferred)
        {
            network.Items.Clear();
            foreach (var adapter in NetworkInterface.GetAllNetworkInterfaces())
            {
                if (adapter.OperationalStatus != OperationalStatus.Up || adapter.NetworkInterfaceType == NetworkInterfaceType.Loopback) continue;
                foreach (var ip in adapter.GetIPProperties().UnicastAddresses)
                    if (ip.Address.AddressFamily == AddressFamily.InterNetwork && ip.IPv4Mask != null)
                        network.Items.Add(new AdapterAddress(adapter.Name, ip.Address, ip.IPv4Mask));
            }
            var match = network.Items.Cast<AdapterAddress>().FirstOrDefault(candidate => candidate.Address.ToString() == preferred);
            if (match != null) network.SelectedItem = match;
            else if (network.Items.Count == 1) network.SelectedIndex = 0;
        }

        private void LoadSettings()
        {
            string preferred = null;
            try
            {
                var path = Path.Combine(folder, "firmware-settings.xml");
                if (File.Exists(path))
                {
                    var settings = XElement.Load(path);
                    int port;
                    if (int.TryParse((string)settings.Element("Port"), out port) && port > 0 && port <= 65535)
                        httpPort.Value = port == 8880 && settings.Attribute("Version") == null ? DefaultHttpPort : port;
                    preferred = (string)settings.Element("Address");
                }
            }
            catch (Exception error) { WriteLog(L.T("Impostazioni non lette · ", "Settings not read · ") + error.Message); }
            try { RefreshNetworks(preferred); }
            catch (NetworkInformationException error) { WriteLog(L.T("Interfacce di rete non lette · ", "Network interfaces not read · ") + error.Message); }
        }

        private string Url() { return "http://" + ((AdapterAddress)network.SelectedItem).Address + ":" + httpPort.Value + "/"; }

        private void ToggleServer()
        {
            if (server != null)
            {
                if (!server.TryStop())
                {
                    MessageBox.Show(this, L.T("Attendi la fine dei trasferimenti e l’avvio del telefono prima di fermare il server.", "Wait for the transfers to finish and the phone to boot before stopping the server."), Text);
                    return;
                }
                server = null;
                UpdateControls();
                return;
            }
            var selected = network.SelectedItem as AdapterAddress;
            if (selected == null)
            {
                MessageBox.Show(this, L.T("Scegli l’IPv4 del PC sulla rete dei telefoni.", "Choose the PC’s IPv4 on the phones’ network."), Text);
                return;
            }
            try
            {
                IPAddress legacyPhone = null;
                if (aliasAddress.Enabled && !string.IsNullOrWhiteSpace(aliasAddress.Text) &&
                    !IPAddress.TryParse(aliasAddress.Text.Trim(), out legacyPhone))
                    throw new ArgumentException(L.T("Inserisci un IPv4 valido per l’alias 5220S.", "Enter a valid IPv4 for the 5220S alias."));
                Directory.CreateDirectory(folder);
                logPath = Path.Combine(folder, "firmware-" + DateTime.Now.ToString("yyyyMMdd-HHmmss-fff") + ".log");
                new XElement("FirmwareServer", new XAttribute("Version", 2), new XElement("Address", selected.Address), new XElement("Port", httpPort.Value))
                    .Save(Path.Combine(folder, "firmware-settings.xml"));
                server = new FirmwareServer(catalogue, selected.Address, selected.Mask, (int)httpPort.Value,
                    !catalogue.Factory && boot.Checked, experimental.Checked,
                    WriteLog, aliasPhone: legacyPhone);
                UpdateControls();
            }
            catch (Exception error)
            {
                WriteLog(L.T("Avvio fallito · ", "Start failed · ") + error.Message);
                MessageBox.Show(this, L.T("Impossibile avviare il server HTTP/TFTP. Controlla se è già aperto un altro server sulle stesse porte.\r\n\r\n", "Cannot start the HTTP/TFTP server. Check whether another server is already using the same ports.\r\n\r\n") + error.Message, Text);
                UpdateControls();
            }
        }

        private void UpdateControls()
        {
            bool running = server != null;
            bool factory = catalogue != null && catalogue.Factory;
            start.Text = running ? L.T("Ferma server", "Stop server") : L.T("Avvia server", "Start server");
            start.Enabled = catalogue != null;
            firmware.Enabled = network.Enabled = refresh.Enabled = httpPort.Enabled = !running;
            aliasAddress.Enabled = !running && (!factory || catalogue.Targets[0].Model == "SMT-i5220S");
            boot.Enabled = !running && !factory;
            experimental.Enabled = boot.Enabled && boot.Checked;
            open.Enabled = running;
            copy.Enabled = running && !factory && boot.Checked;
            openLog.Enabled = logPath != null && File.Exists(logPath);
            status.Text = running ? RunningStatus() : L.T("Server fermo", "Server stopped");
        }

        private string RunningStatus()
        {
            string source = catalogue.Factory ? L.T("Fabbrica · ", "Factory · ") + catalogue.Targets[0].Model : FirmwareCatalogue.Release;
            return source + "  ·  " + Url() + L.T("  ·  TFTP UDP 69  ·  trasferimenti attivi: ", "  ·  TFTP UDP 69  ·  active transfers: ") + server.Active;
        }

        private void WriteLog(string eventText)
        {
            string line = DateTime.Now.ToString("HH:mm:ss.fff") + "  " + eventText;
            queue.Enqueue(line);
            lock (logGate)
            {
                if (logPath == null) return;
                try { File.AppendAllText(logPath, line + Environment.NewLine); }
                catch (Exception error)
                {
                    queue.Enqueue(L.T("Scrittura log non disponibile · ", "Log writing not available · ") + error.Message);
                    logPath = null;
                }
            }
        }

        private void RefreshLog()
        {
            var chunk = new StringBuilder();
            string line;
            for (int i = 0; i < 120 && queue.TryDequeue(out line); ++i) chunk.AppendLine(line);
            if (chunk.Length != 0) logView.AppendText(chunk.ToString());
            if (logView.TextLength > 60000) logView.Lines = logView.Lines.Reverse().Take(220).Reverse().ToArray();
            if (server != null) status.Text = RunningStatus();
        }

        private void Open(string destination)
        {
            if (destination == null) return;
            try { Process.Start(destination); }
            catch (Exception error) { MessageBox.Show(this, error.Message, Text); }
        }

        public bool PrepareToClose()
        {
            if (server == null) return true;
            if (server.Active > 0)
            {
                MessageBox.Show(this, L.T("Il server ha trasferimenti firmware attivi. Attendi prima di chiudere il telecomando.", "The server has active firmware transfers. Wait before closing the remote control."), Text);
                return false;
            }
            if (MessageBox.Show(this, L.T("Il server firmware è attivo. Chiudi solo dopo che i telefoni hanno completato l’aggiornamento. Fermare il server?", "The firmware server is running. Close it only after the phones have finished upgrading. Stop the server?"),
                Text, MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes) return false;
            if (!server.TryStop()) return false;
            server = null;
            return true;
        }

        protected override void OnFormClosing(FormClosingEventArgs e)
        {
            if (e.CloseReason == CloseReason.UserClosing && server != null)
            {
                Hide();
                e.Cancel = true;
            }
            base.OnFormClosing(e);
        }

        protected override void OnFormClosed(FormClosedEventArgs e)
        {
            if (server != null) server.Dispose();
            timer.Stop();
            timer.Dispose();
            base.OnFormClosed(e);
        }
    }
}
