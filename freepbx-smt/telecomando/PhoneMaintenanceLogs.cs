using System;
using System.Diagnostics;
using System.IO;
using System.Net;
using System.Net.Sockets;
using System.Text;
using System.Text.RegularExpressions;

namespace SamsungSmt
{
    internal enum PhoneLog { Firmware, System, Yeastar, Actions }

    internal sealed class PhoneMaintenanceLogs : IDisposable
    {
        public const int Port = 7223;
        private readonly TcpClient client = new TcpClient(AddressFamily.InterNetwork);
        private readonly byte[] input = new byte[4096];
        private NetworkStream stream;
        private int offset, length;

        public static string Read(IPAddress address, string user, string password, PhoneLog log, int port = Port)
        {
            if (address == null || address.AddressFamily != AddressFamily.InterNetwork || address.Equals(IPAddress.Any))
                throw new ArgumentException(L.T("Indica l’IPv4 del telefono.", "Enter the phone’s IPv4."));
            if (!Regex.IsMatch(user ?? "", @"\A[A-Za-z0-9._-]{1,32}\z") || string.IsNullOrEmpty(password) ||
                password.Length > 120 || Regex.IsMatch(password, "[\\x00-\\x1f\\x7f]"))
                throw new ArgumentException(L.T("Indica utente e password di manutenzione validi.", "Enter a valid maintenance user and password."));

            using (var session = new PhoneMaintenanceLogs())
            {
                session.Connect(address, port);
                session.ReceiveUntil(4096, "login:", "username:");
                session.SendLine(user);
                session.ReceiveUntil(4096, "password:");
                session.SendLine(password);
                string welcome = session.ReceiveUntil(4096, "# ", "$ ", "login incorrect", "login:", "username:");
                if (!welcome.EndsWith("# ", StringComparison.Ordinal) && !welcome.EndsWith("$ ", StringComparison.Ordinal))
                    throw new IOException(L.T("Credenziali di manutenzione rifiutate dal telefono.", "Maintenance credentials rejected by the phone."));

                string marker = "SMT_LOG_" + Guid.NewGuid().ToString("N");
                session.SendLine(Criteria(log, marker));
                string report = session.ReceiveUntil(160000, "\n" + marker + "_END\n");
                string start = "\n" + marker + "_START\n";
                int begin = report.IndexOf(start, StringComparison.Ordinal);
                if (begin < 0) throw new IOException(L.T("Il telefono ha restituito un log incompleto.", "The phone returned an incomplete log."));
                begin += start.Length;
                int end = report.Length - marker.Length - "_END\n".Length;
                string body = report.Substring(begin, end - begin).TrimEnd();
                return Regex.Replace(body, "[\\x00-\\x08\\x0b\\x0c\\x0e-\\x1f\\x7f]", "?").Replace("\n", Environment.NewLine);
            }
        }

        private static string Criteria(PhoneLog log, string marker)
        {
            string paths, filter;
            switch (log)
            {
                case PhoneLog.Firmware:
                    paths = "/configs/log/log.txt.0 /configs/log/log.txt";
                    filter = "tolower($0) ~ /upgrade|rfu|tftp|download|checksum|main:ready/ && tolower($0) !~ /auth|password|token|key/";
                    break;
                case PhoneLog.System:
                    paths = "/configs/log/log.txt.0 /configs/log/log.txt";
                    filter = "tolower($0) !~ /authorization|password|token|passphrase/";
                    break;
                case PhoneLog.Yeastar:
                    paths = "/var/tmp/smt-admin/yeastar-status /configs/smt-admin-web/yeastar-history /var/tmp/smt-yeastar.log";
                    filter = "tolower($0) !~ /authorization|password|token|passphrase|[|]provisioning-url[|]/";
                    break;
                case PhoneLog.Actions:
                    paths = "/var/tmp/smt-actions.log";
                    filter = "tolower($0) !~ /authorization|password|token|passphrase/";
                    break;
                default: throw new ArgumentOutOfRangeException("log");
            }
            return "echo " + marker + "_START; for f in " + paths + "; do echo \"[$f]\"; if [ -r \"$f\" ]; then " +
                "awk '" + filter + L.T(" { row[n++%60]=substr($0,1,600) } END { if (!n) print \"Nessun evento\"; ", " { row[n++%60]=substr($0,1,600) } END { if (!n) print \"No events\"; ") +
                L.T("for (i=(n>60?n-60:0);i<n;i++) print row[i%60] }' \"$f\"; else echo \"File non disponibile\"; fi; done; echo ", "for (i=(n>60?n-60:0);i<n;i++) print row[i%60] }' \"$f\"; else echo \"File not available\"; fi; done; echo ") + marker + "_END";
        }

        private void Connect(IPAddress address, int port)
        {
            var pending = client.BeginConnect(address, port, null, null);
            using (var signal = pending.AsyncWaitHandle)
                if (!signal.WaitOne(4000)) throw new IOException(L.T("Il telefono non risponde sulla porta di manutenzione ", "The phone does not answer on maintenance port ") + port + ".");
            client.EndConnect(pending);
            client.SendTimeout = 4000;
            stream = client.GetStream();
        }

        private void SendLine(string value)
        {
            byte[] line = Encoding.UTF8.GetBytes(value + "\r\n");
            try { stream.Write(line, 0, line.Length); }
            finally { Array.Clear(line, 0, line.Length); }
        }

        private int ReceiveByte(Stopwatch clock)
        {
            int remaining = 12000 - (int)clock.ElapsedMilliseconds;
            if (remaining <= 0) throw new IOException(L.T("Tempo di attesa esaurito durante la lettura del telefono.", "Timed out while reading the phone."));
            if (offset >= length)
            {
                stream.ReadTimeout = remaining;
                length = stream.Read(input, 0, input.Length);
                offset = 0;
                if (length == 0) throw new IOException(L.T("Il telefono ha chiuso la sessione di manutenzione.", "The phone closed the maintenance session."));
            }
            return input[offset++];
        }

        private int ReceiveTextByte(Stopwatch clock)
        {
            const int iac = 255, will = 251, wont = 252, @do = 253, dont = 254, sb = 250, se = 240;
            while (true)
            {
                int value = ReceiveByte(clock);
                if (value != iac) return value;
                int command = ReceiveByte(clock);
                if (command == iac) return iac;
                if (command == sb)
                {
                    while (true)
                        if (ReceiveByte(clock) == iac && ReceiveByte(clock) == se) break;
                }
                if (command == will || command == wont || command == @do || command == dont)
                {
                    int option = ReceiveByte(clock);
                    if (command == will || command == @do)
                    {
                        int answer = command == will ? (option == 1 || option == 3 ? @do : dont) : wont;
                        byte[] reply = { iac, (byte)answer, (byte)option };
                        stream.Write(reply, 0, reply.Length);
                    }
                }
            }
        }

        private string ReceiveUntil(int limit, params string[] endings)
        {
            var clock = Stopwatch.StartNew();
            using (var data = new MemoryStream())
            {
                while (data.Length < limit)
                {
                    int value = ReceiveTextByte(clock);
                    if (value == '\r' || value == 0) continue;
                    data.WriteByte((byte)value);
                    foreach (string ending in endings)
                    {
                        if (data.Length < ending.Length || char.ToLowerInvariant((char)value) != ending[ending.Length - 1]) continue;
                        byte[] bytes = data.GetBuffer();
                        int start = (int)data.Length - ending.Length;
                        if (string.Compare(Encoding.ASCII.GetString(bytes, start, ending.Length), ending, StringComparison.OrdinalIgnoreCase) == 0)
                            return Encoding.UTF8.GetString(bytes, 0, (int)data.Length);
                    }
                }
            }
            throw new IOException(L.T("Risposta di manutenzione troppo lunga o non riconosciuta.", "Maintenance reply too long or not recognised."));
        }

        public void Dispose() { client.Close(); }
    }
}
