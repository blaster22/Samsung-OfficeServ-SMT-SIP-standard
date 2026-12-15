using System;
using System.Collections.Generic;
using System.IO;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Threading;
using System.Threading.Tasks;

namespace SamsungSmt
{
    internal sealed class DiscoveredPhone
    {
        public readonly IPAddress Address;
        public readonly PhoneProfile Profile;

        public DiscoveredPhone(IPAddress address, PhoneProfile profile)
        {
            Address = address;
            Profile = profile;
        }

        public override string ToString()
        {
            return Profile == null ? Address.ToString() : Profile.Name + " · " + Address;
        }
    }

    internal static class LanDiscovery
    {
        private const int ParallelConnections = 32;
        private const uint LargestSubnet = 4095; // /20

        public static List<IPAddress> LocalAddresses(out bool limited)
        {
            var targets = new SortedSet<uint>();
            var local = new HashSet<uint>();
            limited = false;
            foreach (NetworkInterface adapter in NetworkInterface.GetAllNetworkInterfaces())
            {
                if (adapter.OperationalStatus != OperationalStatus.Up ||
                    adapter.NetworkInterfaceType == NetworkInterfaceType.Loopback ||
                    adapter.NetworkInterfaceType == NetworkInterfaceType.Tunnel ||
                    adapter.NetworkInterfaceType == NetworkInterfaceType.Ppp) continue;

                foreach (UnicastIPAddressInformation binding in adapter.GetIPProperties().UnicastAddresses)
                {
                    var address = binding.Address;
                    if (address.AddressFamily != AddressFamily.InterNetwork || !IsPrivate(address)) continue;
                    var mask = binding.IPv4Mask;
                    if (mask == null) continue;
                    uint ip = Number(address);
                    uint hostBits = ~Number(mask);
                    local.Add(ip);
                    if (hostBits == 0) continue;
                    if (hostBits > LargestSubnet)
                    {
                        hostBits = LargestSubnet;
                        limited = true;
                    }
                    uint network = ip & ~hostBits;
                    uint first = hostBits == 1 ? 0u : 1u;
                    uint last = hostBits == 1 ? 1u : hostBits - 1;
                    for (uint offset = first; offset <= last; offset++) targets.Add(network + offset);
                }
            }
            targets.ExceptWith(local);
            var addresses = new List<IPAddress>(targets.Count);
            foreach (uint value in targets)
                addresses.Add(new IPAddress(new[] { (byte)(value >> 24), (byte)(value >> 16), (byte)(value >> 8), (byte)value }));
            return addresses;
        }

        private static bool IsPrivate(IPAddress address)
        {
            byte[] octets = address.GetAddressBytes();
            return octets[0] == 10 || octets[0] == 172 && octets[1] >= 16 && octets[1] <= 31 ||
                octets[0] == 192 && octets[1] == 168;
        }

        private static uint Number(IPAddress address)
        {
            byte[] bytes = address.GetAddressBytes();
            return (uint)bytes[0] << 24 | (uint)bytes[1] << 16 | (uint)bytes[2] << 8 | bytes[3];
        }

        public static Task SearchAsync(IList<IPAddress> addresses, IProgress<DiscoveredPhone> found, CancellationToken stop)
        {
            int next = -1;
            var workers = new Task[Math.Min(ParallelConnections, addresses.Count)];
            for (var i = 0; i < workers.Length; i++)
            {
                workers[i] = Task.Run(async () =>
                {
                    while (!stop.IsCancellationRequested)
                    {
                        int index = Interlocked.Increment(ref next);
                        if (index >= addresses.Count) break;
                        IPAddress address = addresses[index];
                        DiscoveredPhone phone = await ProbeAsync(address, stop).ConfigureAwait(false);
                        if (phone != null && !stop.IsCancellationRequested) found.Report(phone);
                    }
                });
            }
            return Task.WhenAll(workers);
        }

        private static async Task<DiscoveredPhone> ProbeAsync(IPAddress address, CancellationToken stop)
        {
            using (var socket = new Socket(AddressFamily.InterNetwork, SocketType.Stream, ProtocolType.Tcp))
            using (var deadline = CancellationTokenSource.CreateLinkedTokenSource(stop))
            using (deadline.Token.Register(socket.Close))
            {
                deadline.CancelAfter(550);
                try
                {
                    var target = new IPEndPoint(address, PhoneClient.Port);
                    await Task.Factory.FromAsync(socket.BeginConnect, socket.EndConnect, target, null).ConfigureAwait(false);
                    deadline.CancelAfter(700);
                    using (var stream = new NetworkStream(socket, false))
                    {
                        var greeting = new byte[PhoneClient.GreetingLength];
                        int received = 0;
                        while (received < greeting.Length)
                        {
                            int count = await stream.ReadAsync(greeting, received, greeting.Length - received, deadline.Token)
                                .ConfigureAwait(false);
                            if (count == 0) return null;
                            received += count;
                        }
                        return PhoneClient.IsGreeting(greeting) ? new DiscoveredPhone(address, PhoneClient.ProfileFromGreeting(greeting)) : null;
                    }
                }
                catch (SocketException) { return null; }
                catch (IOException) { return null; }
                catch (ObjectDisposedException) { return null; }
                catch (OperationCanceledException) { return null; }
                catch (InvalidOperationException)
                {
                    if (!deadline.IsCancellationRequested) throw;
                    return null;
                }
            }
        }
    }
}
