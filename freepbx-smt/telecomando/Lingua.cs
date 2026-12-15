using System;
using System.Globalization;
using System.IO;

namespace SamsungSmt
{
    // Lingua dell'interfaccia: italiano o inglese. Alla prima apertura segue la lingua di Windows,
    // poi la scelta fatta dal menu in alto, salvata accanto alle altre impostazioni.
    internal static class L
    {
        public static bool English { get; private set; }

        private static string FilePath
        {
            get
            {
                return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                    "SamsungSMT", "language.txt");
            }
        }

        public static string T(string italian, string english) { return English ? english : italian; }

        public static void Load()
        {
            English = CultureInfo.CurrentUICulture.TwoLetterISOLanguageName != "it";
            try
            {
                if (File.Exists(FilePath))
                {
                    string value = File.ReadAllText(FilePath).Trim();
                    if (value == "en") English = true;
                    else if (value == "it") English = false;
                }
            }
            catch (Exception) { }
        }

        public static void Save(bool english)
        {
            Directory.CreateDirectory(Path.GetDirectoryName(FilePath));
            File.WriteAllText(FilePath, english ? "en" : "it");
        }
    }
}
