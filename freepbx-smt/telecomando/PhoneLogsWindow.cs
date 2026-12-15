using System;
using System.Drawing;
using System.IO;
using System.Net;
using System.Net.Sockets;
using System.Text;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace SamsungSmt
{
    internal sealed class PhoneLogsWindow : Form
    {
        private readonly TextBox address = new TextBox { Width = 128, MaxLength = 15 };
        private readonly TextBox user = new TextBox { Text = "root", Width = 86, MaxLength = 32 };
        private readonly TextBox password = new TextBox { UseSystemPasswordChar = true, Width = 142, MaxLength = 120 };
        private readonly ComboBox type = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, Width = 165 };
        private readonly Button read = new Button { Text = L.T("Leggi log", "Read log"), AutoSize = true };
        private readonly Button save = new Button { Text = L.T("Salva log…", "Save log…"), AutoSize = true, Enabled = false };
        private readonly Label status = new Label { AutoSize = true };
        private readonly TextBox output = new TextBox { Dock = DockStyle.Fill, Multiline = true, ReadOnly = true,
            ScrollBars = ScrollBars.Both, WordWrap = false, Font = new Font("Consolas", 9F) };

        public PhoneLogsWindow(string phoneAddress)
        {
            Text = L.T("Samsung SMT · Log del telefono", "Samsung SMT · Phone log");
            Icon = System.Drawing.Icon.ExtractAssociatedIcon(Application.ExecutablePath);
            Font = new Font("Segoe UI", 9F);
            StartPosition = FormStartPosition.CenterParent;
            MinimumSize = new Size(625, 370);
            ClientSize = new Size(820, 540);
            address.Text = phoneAddress;
            type.Items.AddRange(new object[] { L.T("Aggiornamento RFU", "RFU upgrade"), L.T("Sistema", "System"), "Yeastar", "Action URL" });
            type.SelectedIndex = 0;
            var layout = new TableLayoutPanel { ColumnCount = 1, RowCount = 4, Dock = DockStyle.Fill, Padding = new Padding(12) };
            for (int i = 0; i < 3; i++) layout.RowStyles.Add(new RowStyle(SizeType.AutoSize));
            layout.RowStyles.Add(new RowStyle(SizeType.Percent, 100F));
            Controls.Add(layout);
            layout.Controls.Add(Flow(Field(L.T("IPv4 del telefono", "Phone IPv4"), address), Field(L.T("Utente manutenzione", "Maintenance user"), user),
                Field(L.T("Password manutenzione", "Maintenance password"), password)), 0, 0);
            layout.Controls.Add(Flow(Field(L.T("Tipo di log", "Log type"), type), read, save), 0, 1);
            status.Text = L.T("Attiva Telnet dal pannello Samsung e inserisci la password di manutenzione del telefono.", "Enable Telnet from the Samsung panel and enter the phone’s maintenance password.");
            layout.Controls.Add(status, 0, 2);
            output.AccessibleName = L.T("Log del telefono Samsung", "Samsung phone log");
            layout.Controls.Add(output, 0, 3);
            read.Click += (sender, args) => ReadLogs();
            save.Click += (sender, args) => SaveLogs();
            AcceptButton = read;
        }

        private static FlowLayoutPanel Flow(params Control[] controls)
        {
            var row = new FlowLayoutPanel { AutoSize = true, Dock = DockStyle.Fill };
            row.Controls.AddRange(controls);
            return row;
        }

        private static FlowLayoutPanel Field(string title, Control field)
        {
            var item = new FlowLayoutPanel { AutoSize = true, WrapContents = false };
            item.Controls.Add(new Label { Text = title, AutoSize = true, Margin = new Padding(3, 7, 3, 3) });
            field.AccessibleName = title;
            item.Controls.Add(field);
            return item;
        }

        private async void ReadLogs()
        {
            IPAddress ip;
            if (!IPAddress.TryParse(address.Text.Trim(), out ip) || ip.AddressFamily != AddressFamily.InterNetwork || ip.Equals(IPAddress.Any))
            {
                status.Text = L.T("Inserisci l’IPv4 del Samsung.", "Enter the Samsung’s IPv4.");
                return;
            }
            if (string.IsNullOrEmpty(user.Text.Trim()) || password.TextLength == 0)
            {
                status.Text = L.T("Inserisci utente e password di manutenzione.", "Enter the maintenance user and password.");
                return;
            }
            string login = user.Text.Trim();
            string secret = password.Text;
            password.Clear();
            var log = (PhoneLog)type.SelectedIndex;
            read.Enabled = save.Enabled = address.Enabled = user.Enabled = password.Enabled = type.Enabled = false;
            output.Clear();
            status.Text = L.T("Lettura da ", "Reading from ") + ip + "…";
            try
            {
                string text = await Task.Run(() => PhoneMaintenanceLogs.Read(ip, login, secret, log));
                if (IsDisposed) return;
                output.Text = text;
                status.Text = L.T("Log letto da ", "Log read from ") + ip + L.T(". Gli orari sono quelli del telefono.", ". Times are from the phone’s clock.");
                save.Enabled = text.Length != 0;
            }
            catch (Exception error)
            {
                if (!IsDisposed) status.Text = L.T("Lettura non riuscita. ", "Read failed. ") + error.Message;
            }
            finally
            {
                if (!IsDisposed) read.Enabled = address.Enabled = user.Enabled = password.Enabled = type.Enabled = true;
            }
        }

        private void SaveLogs()
        {
            using (var dialog = new SaveFileDialog { Filter = L.T("Log di testo (*.txt)|*.txt", "Text log (*.txt)|*.txt"), FileName = "Samsung-SMT-log.txt" })
            {
                if (dialog.ShowDialog(this) != DialogResult.OK) return;
                try { File.WriteAllText(dialog.FileName, output.Text, new UTF8Encoding(false)); }
                catch (Exception error) { MessageBox.Show(this, error.Message, Text); }
            }
        }
    }
}
