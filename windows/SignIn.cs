using System;
using System.Diagnostics;
using System.IO;
using System.Text;
using System.Threading;
using System.Windows.Forms;
using Microsoft.Win32;

// Google refuses embedded browsers, so sign-in happens in the installed one.
internal static class SignIn {
    const string Start = "https://accounts.google.com/ServiceLogin?service=youtube&continue=https%3A%2F%2Fmusic.youtube.com%2F";

    internal static string FindBrowser() {
        foreach (var name in new[]{"chrome.exe","msedge.exe","brave.exe"})
            foreach (var hive in new[]{Registry.CurrentUser,Registry.LocalMachine})
                using (var key = hive.OpenSubKey(@"Software\Microsoft\Windows\CurrentVersion\App Paths\"+name)) {
                    string path = key==null ? null : key.GetValue(null) as string;
                    if (path!=null && File.Exists(path.Trim('"'))) return path.Trim('"');
                }
        throw new InvalidOperationException("Sign-in needs Google Chrome, Microsoft Edge or Brave.");
    }

    // An ordinary window with no debugging attached. It ends on YouTube Music, or when the user closes it.
    static void Visit(string browser, string profile) {
        using (var window = Process.Start(new ProcessStartInfo(browser,
            Browser.Flags(profile)+" --new-window \""+Start+"\"") { UseShellExecute=true })) {
            int arrived = 0;
            while (!window.WaitForExit(500)) {
                window.Refresh();
                arrived = window.MainWindowTitle.Contains("YouTube Music") ? arrived+1 : 0;
                if (arrived>=6) { window.CloseMainWindow(); arrived = 0; }
            }
        }
    }

    internal static void Erase(string dir) {
        for (int i = 0; Directory.Exists(dir); i++) {
            try { Directory.Delete(dir,true); }
            catch (Exception e) {
                if (!(e is IOException || e is UnauthorizedAccessException) || i>=50) throw;
                Thread.Sleep(100);
            }
        }
    }

    static string Ask(string root) {
        string browser = FindBrowser(), profile = Path.Combine(root,"Browser");
        Erase(profile);
        try {
            Visit(browser,profile);
            using (var reader = new Browser(browser,profile)) return reader.Session();
        } finally { Erase(profile); }
    }

    static void Sweep(string root, Mutex turn) {
        try { if (!turn.WaitOne(0)) return; }
        catch (AbandonedMutexException) {}
        try { Erase(Path.Combine(root,"Browser")); }
        catch (Exception e) { if (!(e is IOException || e is UnauthorizedAccessException)) throw; }
        finally { turn.ReleaseMutex(); }
    }

    [STAThread]
    static int Main(string[] args) {
        if (args.Length!=1 || !Console.IsOutputRedirected) return 2;
        string verb = args[0];
        if (verb!="signin" && verb!="signout" && verb!="session") return 2;
        // One sign-in at a time: a second one would erase the first one's profile.
        using (var turn = new Mutex(false,@"Local\BloodyTubeSignIn")) {
            if (verb=="signin") {
                try { if (!turn.WaitOne(0)) return 1; }
                catch (AbandonedMutexException) {}
            }
            try {
                string root = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"BloodyTube","Account");
                var vault = new Vault(root);
                // A sign-in that was killed leaves its signed-in profile behind.
                if (verb!="signin") Sweep(root,turn);
                if (verb=="signout") { vault.Forget(); return 0; }
                string session = verb=="session" ? vault.Load() : Ask(root);
                // Told once; the app shows it and is a guest from then on.
                if (vault.Expired) { vault.Forget(); session = "expired"; }
                if (session=="") return 1;
                if (verb=="signin") vault.Save(session,DateTime.UtcNow.AddDays(30));
                byte[] data = Encoding.UTF8.GetBytes(session);
                using (var output = Console.OpenStandardOutput()) output.Write(data,0,data.Length);
                return 0;
            } catch (Exception error) {
                if (verb=="signin") MessageBox.Show(error is InvalidOperationException ? error.Message :
                    "Sign-in could not finish ("+error.GetType().Name+"). Close the sign-in browser window and try again.",
                    "BloodyTube",MessageBoxButtons.OK,MessageBoxIcon.Warning);
                return 1;
            }
        }
    }
}
