using System;
using System.IO;
using System.Security.Cryptography;
using System.Text;

// Keep the session local to this Windows account. Never put it on a command line.
internal sealed class Vault {
    readonly string file;
    public bool Expired { get; private set; }
    public Vault(string root) { file = Path.Combine(root, "session.dat"); }

    public void Save(string value, DateTime expires) {
        if (String.IsNullOrEmpty(value) || value.IndexOfAny(new [] {'\r','\n','\0'}) >= 0)
            throw new InvalidDataException();
        byte[] clear = Encoding.UTF8.GetBytes(expires.ToUniversalTime().Ticks + "\n" + value);
        byte[] wrapped;
        try { wrapped = ProtectedData.Protect(clear, null, DataProtectionScope.CurrentUser); }
        finally { Array.Clear(clear, 0, clear.Length); }
        Directory.CreateDirectory(Path.GetDirectoryName(file));
        string temp = file + "." + Guid.NewGuid().ToString("N");
        try {
            File.WriteAllBytes(temp, wrapped);
            if (File.Exists(file)) File.Replace(temp, file, null);
            else File.Move(temp, file);
        } finally { File.Delete(temp); }
    }

    public string Load() {
        Expired = false;
        if (!File.Exists(file)) return "";
        byte[] clear;
        try { clear = ProtectedData.Unprotect(File.ReadAllBytes(file), null, DataProtectionScope.CurrentUser); }
        catch (CryptographicException) { return ""; }
        try {
            int split = Array.IndexOf(clear, (byte)10);
            long expires;
            if (split <= 0 || !Int64.TryParse(Encoding.ASCII.GetString(clear,0,split),out expires)) return "";
            Expired = expires <= DateTime.UtcNow.Ticks;
            if (Expired) return "";
            return Encoding.UTF8.GetString(clear, split+1, clear.Length-split-1);
        } finally { Array.Clear(clear, 0, clear.Length); }
    }

    public void Forget() {
        if (Directory.Exists(Path.GetDirectoryName(file))) File.Delete(file);
    }
}
