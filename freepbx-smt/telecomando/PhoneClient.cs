using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Net.Sockets;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;

namespace SamsungSmt
{
    internal sealed class CommandRejected : IOException { }

    internal sealed class PhoneClient : IDisposable
    {
        public const int Port = 8077;
        public const int GreetingLength = 20;

        public static bool IsGreeting(byte[] greeting)
        {
            return greeting.Length == GreetingLength &&
                greeting[0] == 'S' && greeting[1] == 'M' && greeting[2] == 'T' && greeting[3] == '2';
        }

        public static PhoneProfile ProfileFromGreeting(byte[] greeting)
        {
            if (!IsGreeting(greeting)) return null;
            string modelTag = Encoding.ASCII.GetString(greeting, 4, 4);
            if (modelTag == "521S") return PhoneProfile.Smt5210;
            if (modelTag == "522S") return PhoneProfile.Smt5220;
            if (modelTag == "5230") return PhoneProfile.Smt5230;
            return null;
        }

        public PhoneProfile Profile { get; private set; }

        private readonly TcpClient socket = new TcpClient();
        private readonly HMACSHA256 signature;
        private readonly byte[] nonce = new byte[16];
        private NetworkStream stream;
        private uint sequence;

        public PhoneClient(string address, string user, string password)
        {
            byte[] credentials = Encoding.UTF8.GetBytes(user + ":" + password);
            byte[] authorization = Encoding.ASCII.GetBytes(Convert.ToBase64String(credentials));
            signature = new HMACSHA256(authorization);
            Array.Clear(credentials, 0, credentials.Length);
            Array.Clear(authorization, 0, authorization.Length);
            try
            {
                var connection = socket.BeginConnect(address, Port, null, null);
                using (var ready = connection.AsyncWaitHandle)
                {
                    if (!ready.WaitOne(TimeSpan.FromSeconds(4)))
                        throw new IOException(L.T("Il telefono non risponde sulla porta 8077.", "The phone does not answer on port 8077."));
                    socket.EndConnect(connection);
                }
                socket.NoDelay = true;
                socket.ReceiveTimeout = 6500;
                socket.SendTimeout = 5000;
                stream = socket.GetStream();
                byte[] hello = Read(GreetingLength);
                if (!IsGreeting(hello))
                    throw new IOException(L.T("Aggiorna il firmware del telefono alla versione con accesso web.", "Upgrade the phone to the firmware with web access."));
                Buffer.BlockCopy(hello, 4, nonce, 0, nonce.Length);
                try { Request((byte)'P', 0); }
                catch (EndOfStreamException)
                {
                    throw new IOException(L.T("Controlla utente e password del pannello web.", "Check the web panel user and password."));
                }
                Profile = ProfileFromGreeting(hello);
            }
            catch
            {
                Dispose();
                throw;
            }
        }

        private byte[] Read(int size)
        {
            byte[] data = new byte[size];
            int position = 0;
            while (position < size)
            {
                int received = stream.Read(data, position, size - position);
                if (received == 0) throw new EndOfStreamException(L.T("Sessione chiusa dal telefono.", "Session closed by the phone."));
                position += received;
            }
            return data;
        }

        private byte[] Sign(byte direction, byte[] payload)
        {
            byte[] message = new byte[21 + payload.Length];
            Buffer.BlockCopy(nonce, 0, message, 0, nonce.Length);
            for (int index = 0; index < 4; index++)
                message[16 + index] = (byte)(sequence >> (24 - index * 8));
            message[20] = direction;
            Buffer.BlockCopy(payload, 0, message, 21, payload.Length);
            return signature.ComputeHash(message);
        }

        private byte[] Request(byte action, byte argument)
        {
            byte[] request = { action, argument };
            byte[] tag = Sign(0, request);
            byte[] packet = new byte[request.Length + tag.Length];
            Buffer.BlockCopy(request, 0, packet, 0, request.Length);
            Buffer.BlockCopy(tag, 0, packet, request.Length, tag.Length);
            stream.Write(packet, 0, packet.Length);

            byte[] header = Read(3);
            int size = header[1] * 256 + header[2];
            if (size > 2048) throw new IOException(L.T("Risposta del telefono troppo grande.", "Phone reply too large."));
            byte[] data = Read(size);
            byte[] check = Read(32);
            byte[] response = new byte[header.Length + size];
            Buffer.BlockCopy(header, 0, response, 0, header.Length);
            Buffer.BlockCopy(data, 0, response, header.Length, size);
            byte[] expected = Sign(1, response);
            int difference = 0;
            for (int index = 0; index < expected.Length; index++)
                difference |= expected[index] ^ check[index];
            if (difference != 0) throw new IOException(L.T("Risposta del telefono non autenticata.", "Unauthenticated phone reply."));
            sequence++;
            if (header[0] != 1) throw new CommandRejected();
            return data;
        }

        public void Press(byte code) { Request((byte)'K', code); }

        public string[] ReadKeyLabels()
        {
            if (Profile == null) return null;
            byte[] data = Request((byte)'I', 0);
            var labels = new string[Profile.ProgrammableKeys];
            int offset = 0;
            while (offset < data.Length)
            {
                if (data.Length - offset < 2) throw new IOException(L.T("Elenco tasti incompleto.", "Incomplete key list."));
                int position = data[offset++] - 1;
                int length = data[offset++];
                if (position < 0 || position >= labels.Length || length == 0 || length > 64 || length > data.Length - offset)
                    throw new IOException(L.T("Formato delle etichette dei tasti inatteso.", "Unexpected key label format."));
                string text = Encoding.UTF8.GetString(data, offset, length);
                var label = new StringBuilder(text.Length);
                foreach (char character in text)
                    if (!char.IsControl(character)) label.Append(character);
                labels[position] = label.ToString();
                offset += length;
            }
            return labels;
        }

        public byte[] ReadLeds()
        {
            byte[] data = Request((byte)'L', 0);
            if (data.Length != 128) throw new IOException(L.T("Stato LED del telefono inatteso.", "Unexpected phone LED state."));
            return data;
        }

        public byte[] ReadJog()
        {
            byte[] data = Request((byte)'J', 0);
            if (data.Length != 2 || data[0] > 2 || data[1] > 1)
                throw new IOException(L.T("Stato della rotella inatteso.", "Unexpected jog dial state."));
            return data;
        }

        public Bitmap ReadKeyDisplay() { return DecodeDisplay(Request((byte)'D', 0)); }

        public Bitmap ReadDisplay() { return DecodeDisplay(Request((byte)'F', 0)); }

        private static Bitmap DecodeDisplay(byte[] data)
        {
            if (data.Length != 1086 || data[0] != 'B' || data[1] != 'M' ||
                BitConverter.ToInt32(data, 10) != 62 || BitConverter.ToInt32(data, 18) != 128 ||
                BitConverter.ToInt32(data, 22) != 64 || BitConverter.ToInt16(data, 28) != 1)
                throw new IOException(L.T("Formato del display inatteso.", "Unexpected display format."));

            var display = new Bitmap(128, 64, PixelFormat.Format24bppRgb);
            BitmapData pixels = display.LockBits(new Rectangle(0, 0, 128, 64), ImageLockMode.WriteOnly,
                                                 PixelFormat.Format24bppRgb);
            try
            {
                bool zeroIsLight = data[54] + data[55] + data[56] > data[58] + data[59] + data[60];
                byte[] row = new byte[128 * 3];
                for (int y = 0; y < 64; y++)
                {
                    int offset = 62 + (63 - y) * 16;
                    for (int x = 0; x < 128; x++)
                    {
                        bool light = ((data[offset + x / 8] >> (7 - x % 8) & 1) == 0) == zeroIsLight;
                        row[x * 3] = light ? (byte)178 : (byte)42;
                        row[x * 3 + 1] = light ? (byte)212 : (byte)47;
                        row[x * 3 + 2] = light ? (byte)191 : (byte)29;
                    }
                    Marshal.Copy(row, 0, IntPtr.Add(pixels.Scan0, y * pixels.Stride), row.Length);
                }
            }
            finally { display.UnlockBits(pixels); }
            return display;
        }

        public void Dispose()
        {
            socket.Close();
            signature.Dispose();
        }
    }
}
