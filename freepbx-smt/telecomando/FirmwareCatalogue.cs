using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Reflection;
using System.Security.Cryptography;
using System.Text;
using System.Xml.Linq;

namespace SamsungSmt
{
    internal sealed class FirmwareTarget
    {
        public readonly string Model, Manifest, ArchiveName, Digest;
        public readonly bool Experimental;
        public string Version { get; set; }
        public string Directory { get { return "/models/" + Model; } }

        public readonly bool Factory;

        public FirmwareTarget(string model, string manifest, string digest, bool experimental, bool factory = false)
        {
            Model = model;
            Manifest = manifest;
            Digest = digest;
            Experimental = experimental;
            Factory = factory;
            ArchiveName = model + "-SCME-V02.90" + (factory ? "-fabbrica.zip" : FirmwareCatalogue.Release + "-Yeastar-Telecomando.zip");
        }
    }

    internal sealed class FirmwareAsset
    {
        public readonly byte[] Data;
        public readonly string ContentType, Model;
        public readonly bool Main;

        public FirmwareAsset(byte[] data, string contentType, string model = "", bool main = false)
        {
            Data = data;
            ContentType = contentType;
            Model = model;
            Main = main;
        }
    }

    internal sealed class FirmwareCatalogue
    {
        public const string Release = "P32";
        public const string BinaryType = "application/octet-stream";
        public const string XmlType = "text/xml";
        private readonly Dictionary<string, FirmwareAsset> assets =
            new Dictionary<string, FirmwareAsset>(StringComparer.OrdinalIgnoreCase);
        private static readonly FirmwareTarget[] PortedTargets = {
            new FirmwareTarget("SMT-i5210S", "rfu_smti5210S.xml", "78d53b64c58b54d80753e5ab936bf2de9df92e0b0be79d9511144b1f3c878f19", false),
            new FirmwareTarget("SMT-i5220S", "rfu_smti5220S.xml", "46cb771fabd1c57e7190f6786acc7e1902d9d40624f7fb007f84cf615307df2e", false),
            new FirmwareTarget("SMT-i5230", "rfu_smti5230.xml", "150cf7743bada72ba217f689be129cd4c9230332670c2c7a301c78c6034ac28a", true)
        };
        private static readonly FirmwareTarget[] FactoryTargets = {
            new FirmwareTarget("SMT-i5210S", "rfu_smti5210S.xml", "c6cd02c9ace9fdea6bf1a85085f151371934777801c11404d7680c5b9bc51859", false, true),
            new FirmwareTarget("SMT-i5220S", "rfu_smti5220S.xml", "709beac9521b2e4d7abd9f0c9120f7f6f4c4a8bc38bfecae3636488e3a2cc32a", false, true),
            new FirmwareTarget("SMT-i5230", "rfu_smti5230.xml", "3b8fd31d2c29fa712f30caa2afb2f2feb4fbf082809e386d61682a00eec6fc55", false, true)
        };
        public static IEnumerable<string> FactoryModels { get { return FactoryTargets.Select(target => target.Model); } }
        public readonly FirmwareTarget[] Targets;
        public readonly bool Factory;

        public FirmwareCatalogue() : this(PortedTargets) { }

        public static FirmwareCatalogue ForFactory(string model)
        {
            var target = FactoryTargets.Single(candidate => candidate.Model == model);
            return new FirmwareCatalogue(new[] { target });
        }

        private FirmwareCatalogue(FirmwareTarget[] targets)
        {
            Factory = targets[0].Factory;
            Targets = targets.Select(target => new FirmwareTarget(target.Model, target.Manifest, target.Digest,
                target.Experimental, target.Factory)).ToArray();
            foreach (var target in Targets) Load(target);
        }

        private static string Hex(byte[] value)
        {
            return BitConverter.ToString(value).Replace("-", "").ToLowerInvariant();
        }

        private static byte[] Read(Stream source)
        {
            using (var buffer = new MemoryStream())
            {
                source.CopyTo(buffer);
                return buffer.ToArray();
            }
        }

        private static byte[] Entry(ZipArchive zip, string name, long maxSize)
        {
            var entry = zip.GetEntry(name);
            if (entry == null || entry.Length <= 0 || entry.Length > maxSize)
                throw new InvalidDataException(L.T("Voce RFU assente o non valida: ", "Missing or invalid RFU entry: ") + name);
            using (var source = entry.Open()) return Read(source);
        }

        private void Load(FirmwareTarget target)
        {
            byte[] package;
            string resource = (target.Factory ? "SamsungSmt.Factory." : "SamsungSmt.Firmware.") + target.Model + ".zip";
            using (var source = Assembly.GetExecutingAssembly().GetManifestResourceStream(resource))
            {
                if (source == null) throw new InvalidDataException(L.T("Pacchetto incluso mancante: ", "Bundled package missing: ") + target.Model);
                package = Read(source);
            }
            using (var sha = SHA256.Create())
                if (Hex(sha.ComputeHash(package)) != target.Digest)
                    throw new InvalidDataException(L.T("SHA-256 dello ZIP errato: ", "Wrong ZIP SHA-256: ") + target.Model);

            using (var zip = new ZipArchive(new MemoryStream(package, false), ZipArchiveMode.Read))
            {
                byte[] manifest = Entry(zip, target.Manifest, 16384);
                var partitions = XDocument.Parse(Encoding.UTF8.GetString(manifest)).Descendants("Partition").ToArray();
                if (partitions.Length != 2 || !partitions.Any(p => (string)p.Attribute("Type") == "BOOT" && (string)p.Element("Upgrade") == "N"))
                    throw new InvalidDataException(L.T("Il pacchetto deve mantenere il BOOT: ", "The package must keep the BOOT: ") + target.Model);
                var main = partitions.Single(p => (string)p.Attribute("Type") == "MAIN");
                string path = (string)main.Element("Path");
                string suffix = target.Model.Substring(4);
                string expectedVersion = suffix + "-V02.90" + (target.Factory ? "" : Release);
                string imageName = suffix + "_pkg-" + expectedVersion + (target.Factory ? ".bin" : "-servizi.bin");
                target.Version = (string)main.Element("Version");
                if ((string)main.Element("Upgrade") != "Y" || target.Version != expectedVersion ||
                    path != "ITP-SERIES/sec_smt-" + suffix + "/" + imageName)
                    throw new InvalidDataException(L.T("MAIN incompatibile: ", "Incompatible MAIN: ") + target.Model);
                byte[] image = Entry(zip, path, 12 * 1024 * 1024);
                int size;
                using (var md5 = MD5.Create())
                    if (!int.TryParse((string)main.Element("FileSize"), NumberStyles.None, CultureInfo.InvariantCulture, out size) ||
                        size != image.Length || !string.Equals(Hex(md5.ComputeHash(image)), (string)main.Element("Checksum"), StringComparison.OrdinalIgnoreCase))
                        throw new InvalidDataException(L.T("Verifica MAIN fallita: ", "MAIN check failed: ") + target.Model);

                var xml = new FirmwareAsset(manifest, XmlType, target.Model);
                var binary = new FirmwareAsset(image, BinaryType, target.Model, true);
                string folder = path.Substring(0, path.LastIndexOf('/') + 1);
                AddModel(target, target.Manifest, xml, true);
                AddModel(target, folder + target.Manifest, xml, true);
                AddModel(target, "rfu.xml", xml, false);
                AddModel(target, path, binary, true);
                AddModel(target, Path.GetFileName(path), binary, true);
                if (target.Model == "SMT-i5220S")
                {
                    const string alias = "rfu_smti5220.xml";
                    AddModel(target, alias, xml, false);
                    AddModel(target, folder + alias, xml, true);
                }
                AddModel(target, target.ArchiveName, new FirmwareAsset(package, "application/zip", target.Model), false);
            }
        }

        private void AddModel(FirmwareTarget target, string name, FirmwareAsset asset, bool root)
        {
            assets.Add(target.Directory + "/" + name, asset);
            if (root) assets.Add("/" + name, asset);
        }

        public FirmwareAsset Resolve(string request, string ip, int port, bool offerBoot, bool includeExperimental,
            string userAgent, bool allow5220Alias, bool alreadyTransferred)
        {
            string path;
            try { path = "/" + Uri.UnescapeDataString(request.Split('?')[0]).Replace('\\', '/').TrimStart('/'); }
            catch (UriFormatException) { return null; }
            if (path == "/") return Index();
            FirmwareAsset asset;
            if (assets.TryGetValue(path, out asset)) return asset;
            if (allow5220Alias && path.Equals("/rfu_smti5220.xml", StringComparison.OrdinalIgnoreCase) &&
                assets.TryGetValue("/models/SMT-i5220S/rfu_smti5220.xml", out asset)) return asset;
            if (Factory || !offerBoot) return null;

            bool common = path.Equals("/sec_boot.xml", StringComparison.OrdinalIgnoreCase) ||
                path.Equals("/profiles/sec_boot.xml", StringComparison.OrdinalIgnoreCase);
            var eligible = Targets.Where(target => (includeExperimental || !target.Experimental) &&
                (common || path.Equals(target.Directory + "/sec_boot.xml", StringComparison.OrdinalIgnoreCase)));
            if (!common && !eligible.Any()) return null;
            if (alreadyTransferred) eligible = Enumerable.Empty<FirmwareTarget>();
            var client = System.Text.RegularExpressions.Regex.Match(userAgent ?? "", @"\bSMT-i\d{4}S?\b", System.Text.RegularExpressions.RegexOptions.IgnoreCase);
            if (client.Success) eligible = eligible.Where(target => target.Model.Equals(client.Value, StringComparison.OrdinalIgnoreCase));
            var version = System.Text.RegularExpressions.Regex.Match(userAgent ?? "", @"\bV(\d{1,2})\.(\d{1,2})(?:P(\d{1,4}))?\b", System.Text.RegularExpressions.RegexOptions.IgnoreCase);
            if (version.Success)
            {
                int current = int.Parse(version.Groups[1].Value, CultureInfo.InvariantCulture) * 100 + int.Parse(version.Groups[2].Value, CultureInfo.InvariantCulture);
                int patch = version.Groups[3].Success ? int.Parse(version.Groups[3].Value, CultureInfo.InvariantCulture) : 0;
                if (current > 290 || (current == 290 && patch >= int.Parse(Release.Substring(1), CultureInfo.InvariantCulture)))
                    eligible = Enumerable.Empty<FirmwareTarget>();
            }
            var models = eligible.ToArray();
            var doc = new XElement("BootProfile",
                new XElement("version_info", models.Select(target => new XElement("firmware",
                    new XAttribute("model", target.Model), new XAttribute("main_ver", target.Version)))),
                new XElement("upgrade_server", models.Select(target => new XElement("info", new XAttribute("model", target.Model),
                    new XAttribute("ip", ip), new XAttribute("type", "http"), new XAttribute("dir", target.Directory),
                    new XAttribute("port", port)))));
            return new FirmwareAsset(Encoding.UTF8.GetBytes("<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n" + doc), XmlType);
        }

        private FirmwareAsset Index()
        {
            var html = new StringBuilder("<!doctype html><meta charset=utf-8><title>Firmware Samsung SMT</title>" +
                "<h1>Firmware Samsung SMT</h1><p>" + (Factory ? L.T("Samsung di fabbrica · solo MAIN", "Samsung factory · MAIN only") : L.T("Pacchetti RFU ", "RFU packages ") + Release) +
                L.T(". Controlla il modello sulla targhetta del telefono.</p><ul>", ". Check the model on the phone’s label.</p><ul>"));
            foreach (var target in Targets)
            {
                html.Append("<li><strong>").Append(target.Model).Append("</strong> · ").Append(target.Version);
                if (target.Experimental) html.Append(L.T(" · sperimentale", " · experimental"));
                html.Append(" · <a href=\"").Append(target.Directory).Append('/').Append(target.ArchiveName)
                    .Append("\">ZIP</a> · <a href=\"").Append(target.Directory).Append('/').Append(target.Manifest).Append("\">RFU</a></li>");
            }
            html.Append(L.T("</ul><p>Usa S/W Upgrade sul telefono e verifica la versione dopo il riavvio.</p>", "</ul><p>Use S/W Upgrade on the phone and check the version after the restart.</p>"));
            return new FirmwareAsset(Encoding.UTF8.GetBytes(html.ToString()), "text/html; charset=utf-8");
        }
    }
}
