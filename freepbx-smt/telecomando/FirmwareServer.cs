using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Net;
using System.Net.Sockets;
using System.Text;
using System.Threading;

namespace SamsungSmt
{
    // Conteggio anonimo delle installazioni. Dopo un MAIN consegnato il telecomando scarica un file di
    // pochi byte, uno per modello, dalla release "contatore" del repository GitHub: GitHub tiene il
    // numero di download di ogni file e quello è il contatore. Non si invia nient'altro: niente IP o MAC
    // dei telefoni, niente nomi. Senza Internet il conteggio si perde e l'aggiornamento prosegue uguale.
    internal static class FlashCounter
    {
        // Repository GitHub con la release "contatore". Vuoto: conteggio disattivato.
        public static readonly string Repository = "blaster22/Samsung-OfficeServ-SMT-SIP-standard";
        public const string Tag = "contatore";

        public static string AssetName(string model) { return "flash-" + model + ".txt"; }

        public static void Count(string model, Action<string> log)
        {
            if (Repository == "") return;
            ThreadPool.QueueUserWorkItem(delegate
            {
                try
                {
                    ServicePointManager.SecurityProtocol |= (SecurityProtocolType)3072; // TLS 1.2
                    var request = (HttpWebRequest)WebRequest.Create("https://github.com/" + Repository +
                        "/releases/download/" + Tag + "/" + AssetName(model));
                    request.UserAgent = "Samsung-SMT-Telecomando/" + FirmwareCatalogue.Release;
                    request.Timeout = request.ReadWriteTimeout = 15000;
                    using (var response = request.GetResponse())
                    using (var stream = response.GetResponseStream())
                        stream.Read(new byte[256], 0, 256);
                    log(model + L.T(" · installazione conteggiata", " · installation counted"));
                }
                catch (Exception) { }
            });
        }
    }

    internal sealed class FirmwareServer : IDisposable
    {
        public const int TftpPort = 69, FirstTransferPort = 12000, TransferSlots = 8;
        private readonly FirmwareCatalogue catalogue;
        private readonly IPAddress address, mask;
        private readonly IPAddress aliasPhone;
        private readonly int httpPort, firstTransferPort;
        private readonly bool offerBoot, includeExperimental;
        private readonly Action<string> log;
        private readonly TcpListener http;
        private readonly UdpClient tftp;
        private readonly object gate = new object();
        private readonly Dictionary<IPEndPoint, int> transfers = new Dictionary<IPEndPoint, int>();
        private readonly HashSet<IPAddress> completedClients = new HashSet<IPAddress>();
        private readonly HashSet<string> countedFlashes = new HashSet<string>();
        private volatile bool running;
        private int httpClients;
        public int Active { get { lock (gate) return httpClients + transfers.Count; } }

        public FirmwareServer(FirmwareCatalogue catalogue, IPAddress address, IPAddress mask, int httpPort,
            bool offerBoot, bool includeExperimental, Action<string> log, int tftpPort = TftpPort,
            int transferPort = FirstTransferPort, IPAddress aliasPhone = null)
        {
            this.catalogue = catalogue;
            this.address = address;
            this.mask = mask;
            this.httpPort = httpPort;
            this.offerBoot = offerBoot;
            this.includeExperimental = includeExperimental;
            this.log = log;
            if (aliasPhone != null && (aliasPhone.AddressFamily != AddressFamily.InterNetwork || aliasPhone.Equals(address) ||
                aliasPhone.Equals(IPAddress.Any) || !Permits(aliasPhone)))
                throw new ArgumentException(L.T("L’IPv4 per l’alias 5220S deve appartenere a un telefono della sottorete selezionata.", "The IPv4 for the 5220S alias must belong to a phone in the selected subnet."));
            this.aliasPhone = aliasPhone;
            firstTransferPort = transferPort;
            http = new TcpListener(address, httpPort) { ExclusiveAddressUse = true };
            tftp = new UdpClient(AddressFamily.InterNetwork) { ExclusiveAddressUse = true };
            try
            {
                http.Start(8);
                tftp.Client.Bind(new IPEndPoint(address, tftpPort));
            }
            catch
            {
                http.Stop();
                tftp.Close();
                throw;
            }
            running = true;
            StartBackground(ListenHttp);
            StartBackground(ListenTftp);
            string source = catalogue.Factory ? L.T("Fabbrica · ", "Factory · ") + catalogue.Targets[0].Model : FirmwareCatalogue.Release;
            log(L.T("Server avviato · ", "Server started · ") + source + " · HTTP " + address + ":" + httpPort + " · TFTP " + address + ":" + tftpPort);
        }

        private static void StartBackground(ThreadStart work)
        {
            new Thread(work) { IsBackground = true }.Start();
        }

        private bool Permits(IPAddress client)
        {
            byte[] local = address.GetAddressBytes(), net = mask.GetAddressBytes(), remote = client.GetAddressBytes();
            return Enumerable.Range(0, 4).All(i => (local[i] & net[i]) == (remote[i] & net[i]));
        }

        private void ListenHttp()
        {
            while (running)
            {
                TcpClient client;
                try { client = http.AcceptTcpClient(); }
                catch (SocketException error) { if (running) log("HTTP · " + error.Message); return; }
                catch (ObjectDisposedException) { return; }
                lock (gate)
                {
                    if (!running || httpClients >= 8 || !Permits(((IPEndPoint)client.Client.RemoteEndPoint).Address))
                    {
                        client.Close();
                        continue;
                    }
                    ++httpClients;
                }
                ThreadPool.QueueUserWorkItem(ServeHttp, client);
            }
        }

        private static string ReadLine(Stream stream, Stopwatch clock, ref int remaining)
        {
            var line = new StringBuilder();
            while (--remaining >= 0 && clock.ElapsedMilliseconds < 5000)
            {
                int value = stream.ReadByte();
                if (value == -1) return null;
                if (value == '\n') return line.ToString().TrimEnd('\r');
                if (value > 127 || (value < 32 && value != '\r' && value != '\t')) return null;
                line.Append((char)value);
            }
            return null;
        }

        private void ServeHttp(object state)
        {
            var client = (TcpClient)state;
            var clientAddress = ((IPEndPoint)client.Client.RemoteEndPoint).Address;
            string peer = clientAddress.ToString();
            string request = L.T("richiesta", "request");
            try
            {
                using (client)
                {
                    client.ReceiveTimeout = 2000;
                    client.SendTimeout = 5000;
                    using (var stream = client.GetStream())
                    {
                        int remaining = 8192;
                        var clock = Stopwatch.StartNew();
                        string first = ReadLine(stream, clock, ref remaining);
                        if (first == null) return;
                        string[] fields = first.Split(' ');
                        if (fields.Length != 3 || !fields[1].StartsWith("/", StringComparison.Ordinal) || fields[1].Length > 512 ||
                            (fields[2] != "HTTP/1.0" && fields[2] != "HTTP/1.1"))
                        {
                            Reply(stream, "400 Bad Request");
                            return;
                        }
                        if (fields[0] != "GET" && fields[0] != "HEAD")
                        {
                            Reply(stream, "405 Method Not Allowed");
                            return;
                        }
                        request = Label(fields[1]);
                        string header, agent = "";
                        while ((header = ReadLine(stream, clock, ref remaining)) != null && header.Length != 0)
                            if (header.StartsWith("User-Agent:", StringComparison.OrdinalIgnoreCase)) agent = header.Substring(11).Trim();
                        if (header == null) return;
                        var asset = Resolve(fields[1], clientAddress, agent);
                        if (asset == null)
                        {
                            Reply(stream, "404 Not Found");
                            log("HTTP " + peer + " · 404 · " + request);
                            return;
                        }
                        string tag = TransferLabel("HTTP", peer, request, asset);
                        log(tag + " · " + fields[0] + " · " + asset.Data.Length + " byte");
                        Reply(stream, "200 OK", asset);
                        if (fields[0] == "HEAD") return;
                        int progress = 25;
                        for (int position = 0; position < asset.Data.Length;)
                        {
                            int count = Math.Min(32768, asset.Data.Length - position);
                            stream.Write(asset.Data, position, count);
                            position += count;
                            ReportProgress(asset, tag, position, ref progress);
                        }
                        MarkTransfer(clientAddress, asset);
                        log(tag + L.T(" · trasferimento completato", " · transfer complete"));
                        CountFlash(clientAddress, asset);
                    }
                }
            }
            catch (Exception error)
            {
                log("HTTP " + peer + " · " + request + L.T(" · interrotto: ", " · interrupted: ") + error.Message);
            }
            finally { lock (gate) --httpClients; }
        }

        private static void Reply(Stream stream, string status, FirmwareAsset asset = null)
        {
            string header = "HTTP/1.0 " + status + "\r\nConnection: close\r\nContent-Length: " +
                (asset == null ? 0 : asset.Data.Length) + "\r\n" +
                (asset == null ? "" : "Content-Type: " + asset.ContentType + "\r\nCache-Control: no-store\r\n") + "\r\n";
            byte[] data = Encoding.ASCII.GetBytes(header);
            stream.Write(data, 0, data.Length);
        }

        private static string Label(string request)
        {
            return new string(request.Split('?')[0].Where(c => c >= 32 && c <= 126).Take(256).ToArray());
        }

        private FirmwareAsset Resolve(string request, IPAddress client, string agent)
        {
            bool alreadyTransferred;
            lock (gate) alreadyTransferred = completedClients.Contains(client);
            return catalogue.Resolve(request, address.ToString(), httpPort, offerBoot, includeExperimental,
                agent, client.Equals(aliasPhone), alreadyTransferred);
        }

        private void MarkTransfer(IPAddress client, FirmwareAsset asset)
        {
            if (!offerBoot || !asset.Main) return;
            lock (gate) completedClients.Add(client);
        }

        // Un MAIN del progetto consegnato per intero conta come un'installazione, una volta per telefono
        // e modello finché il server resta acceso. Vedi FlashCounter.
        private void CountFlash(IPAddress client, FirmwareAsset asset)
        {
            if (!asset.Main || catalogue.Factory || asset.Model == "") return;
            lock (gate) if (!countedFlashes.Add(client + "/" + asset.Model)) return;
            FlashCounter.Count(asset.Model, log);
        }

        private static string TransferLabel(string protocol, string peer, string request, FirmwareAsset asset)
        {
            return protocol + " " + peer + " · " + (asset.Model == "" ? "" : asset.Model + " · ") + request;
        }

        private void ReportProgress(FirmwareAsset asset, string tag, int sent, ref int next)
        {
            if (!asset.Main || next >= 100 || sent * 100L < asset.Data.Length * (long)next) return;
            log(tag + " · " + next + "%");
            next += 25;
        }

        private static byte[] TftpError(int code, string message)
        {
            return new byte[] { 0, 5, 0, (byte)code }.Concat(Encoding.ASCII.GetBytes(message + "\0")).ToArray();
        }

        private void RejectTftp(IPEndPoint client, int code, string message)
        {
            byte[] reply = TftpError(code, message);
            try { tftp.Send(reply, reply.Length, client); }
            catch (SocketException) { }
            catch (ObjectDisposedException) { }
        }

        private void ListenTftp()
        {
            while (running)
            {
                var client = new IPEndPoint(IPAddress.Any, 0);
                byte[] packet;
                try { packet = tftp.Receive(ref client); }
                catch (SocketException error)
                {
                    if (!running) return;
                    if (error.SocketErrorCode == SocketError.ConnectionReset) continue;
                    log("TFTP · " + error.Message);
                    return;
                }
                catch (ObjectDisposedException) { return; }
                if (!Permits(client.Address)) continue;
                if (packet.Length < 4 || packet.Length > 1024 || packet[0] != 0 || packet[1] != 1 || packet[packet.Length - 1] != 0)
                {
                    RejectTftp(client, 4, "Read requests only");
                    continue;
                }
                string[] fields = Encoding.ASCII.GetString(packet, 2, packet.Length - 3).Split('\0');
                if (fields.Length < 2 || fields.Length % 2 != 0 || !fields[1].Equals("octet", StringComparison.OrdinalIgnoreCase))
                {
                    RejectTftp(client, 4, "Invalid request or mode");
                    continue;
                }
                FirmwareAsset asset = Resolve(fields[0], client.Address, "");
                if (asset == null || (asset.ContentType != FirmwareCatalogue.XmlType && asset.ContentType != FirmwareCatalogue.BinaryType))
                {
                    RejectTftp(client, 1, "File not found");
                    log("TFTP " + client.Address + L.T(" · file non disponibile · ", " · file not available · ") + Label(fields[0]));
                    continue;
                }
                int port;
                lock (gate)
                {
                    if (!running) return;
                    if (transfers.ContainsKey(client)) continue;
                    port = Enumerable.Range(firstTransferPort, TransferSlots).FirstOrDefault(candidate => !transfers.ContainsValue(candidate));
                    if (port != 0) transfers.Add(client, port);
                }
                if (port == 0)
                {
                    RejectTftp(client, 0, "Server busy");
                    continue;
                }
                var target = client;
                ThreadPool.QueueUserWorkItem(ignored => ServeTftp(target, port, fields, asset));
            }
        }

        private void ServeTftp(IPEndPoint client, int port, string[] fields, FirmwareAsset asset)
        {
            string tag = TransferLabel("TFTP", client.Address.ToString(), Label(fields[0]), asset);
            try
            {
                using (var socket = new UdpClient(AddressFamily.InterNetwork) { ExclusiveAddressUse = true })
                {
                    socket.Client.Bind(new IPEndPoint(address, port));
                    socket.Connect(client);
                    int blockSize = 512, timeout = 1500;
                    var options = new StringBuilder();
                    var accepted = new HashSet<string>();
                    for (int i = 2; i < fields.Length; i += 2)
                    {
                        string name = fields[i].ToLowerInvariant();
                        int value;
                        if (!int.TryParse(fields[i + 1], NumberStyles.None, CultureInfo.InvariantCulture, out value) || !accepted.Add(name)) continue;
                        if (name == "blksize" && value >= 8 && value <= 65464)
                        {
                            blockSize = Math.Min(1468, value);
                            options.Append("blksize\0").Append(blockSize).Append('\0');
                        }
                        if (name == "tsize" && value == 0) options.Append("tsize\0").Append(asset.Data.Length).Append('\0');
                        if (name == "timeout" && value >= 1 && value <= 5)
                        {
                            timeout = value * 1000;
                            options.Append("timeout\0").Append(value).Append('\0');
                        }
                    }
                    log(tag + L.T(" · richiesta · ", " · request · ") + asset.Data.Length + " byte");
                    if (options.Length != 0)
                        SendBlock(socket, new byte[] { 0, 6 }.Concat(Encoding.ASCII.GetBytes(options.ToString())).ToArray(), 0, timeout);
                    var data = new byte[blockSize + 4];
                    data[1] = 3;
                    int offset = 0, block = 1, progress = 25;
                    while (true)
                    {
                        int length = Math.Min(blockSize, asset.Data.Length - offset);
                        data[2] = (byte)(block >> 8);
                        data[3] = (byte)block;
                        Buffer.BlockCopy(asset.Data, offset, data, 4, length);
                        SendBlock(socket, data, block, timeout, length + 4);
                        offset += length;
                        ReportProgress(asset, tag, offset, ref progress);
                        if (length < blockSize) break;
                        block = (block + 1) & 65535;
                    }
                }
                MarkTransfer(client.Address, asset);
                log(tag + L.T(" · trasferimento completato", " · transfer complete"));
                CountFlash(client.Address, asset);
            }
            catch (Exception error)
            {
                log(tag + L.T(" · interrotto: ", " · interrupted: ") + error.Message);
            }
            finally { lock (gate) transfers.Remove(client); }
        }

        private static void SendBlock(UdpClient socket, byte[] packet, int block, int timeout, int count = 0)
        {
            var source = new IPEndPoint(IPAddress.Any, 0);
            for (int attempt = 0; attempt < 5; ++attempt)
            {
                socket.Send(packet, count == 0 ? packet.Length : count);
                var clock = Stopwatch.StartNew();
                for (int remaining = timeout; remaining > 0; remaining = timeout - (int)clock.ElapsedMilliseconds)
                {
                    socket.Client.ReceiveTimeout = remaining;
                    byte[] reply;
                    try { reply = socket.Receive(ref source); }
                    catch (SocketException error)
                    {
                        if (error.SocketErrorCode != SocketError.TimedOut) throw;
                        break;
                    }
                    if (reply.Length >= 4 && reply[0] == 0 && reply[1] == 5) throw new IOException(L.T("Il telefono ha rifiutato il trasferimento TFTP.", "The phone refused the TFTP transfer."));
                    if (reply.Length == 4 && reply[0] == 0 && reply[1] == 4 && ((reply[2] << 8) | reply[3]) == block) return;
                }
            }
            throw new IOException(L.T("Nessun ACK TFTP per il blocco ", "No TFTP ACK for block ") + block + ".");
        }

        public bool TryStop()
        {
            lock (gate)
            {
                if (httpClients != 0 || transfers.Count != 0) return false;
                Dispose();
                return true;
            }
        }

        public void Dispose()
        {
            lock (gate)
            {
                if (!running) return;
                running = false;
                http.Stop();
                tftp.Close();
                log(L.T("Server fermato", "Server stopped"));
            }
        }
    }
}
