using System;
using System.IO;
using System.Text;
using Map = System.Collections.Generic.Dictionary<string,object>;

class SessionTests {
    static void Check(bool ok) { if (!ok) throw new Exception("Session assertion failed"); }

    static void Put(Browser browser, string name, string value, string domain) {
        browser.Call("Storage.setCookies",new Map{{"cookies",new[]{new Map{{"name",name},{"value",value},{"domain",domain},
            {"path","/"},{"secure",true},{"expires",(DateTime.UtcNow.AddDays(9)-new DateTime(1970,1,1)).TotalSeconds}}}}});
    }

    static void Main() {
        string dir = Path.Combine(Path.GetTempPath(),"bloodytube test "+Guid.NewGuid().ToString("N"));
        try {
            var vault = new Vault(dir);
            string file = Path.Combine(dir,"session.dat"), value = "synthetic-"+Guid.NewGuid().ToString("N");
            Check(vault.Load()=="");
            vault.Save(value,DateTime.UtcNow.AddHours(1));
            Check(new Vault(dir).Load()==value);
            Check(!Encoding.UTF8.GetString(File.ReadAllBytes(file)).Contains(value));
            vault.Save("expired",DateTime.UtcNow.AddSeconds(-2));
            Check(vault.Load()=="" && vault.Expired);
            File.WriteAllBytes(file,new byte[]{1,2,3});
            Check(vault.Load()=="" && !vault.Expired);
            vault.Forget();
            Check(!File.Exists(file));
            Console.WriteLine("Passed DPAPI save, restore, expiry, corruption and sign-out");

            string exe = SignIn.FindBrowser(), profile = Path.Combine(dir,"Browser");
            using (var browser = new Browser(exe,profile)) {
                Put(browser,"PREF","guest",".youtube.com");
                Put(browser,"SAPISID","other",".google.com");
                Check(browser.Session()=="");
                Put(browser,"SAPISID",value,".youtube.com");
            }
            // A new process must read what the closed one left on disk, as after a real sign-in.
            using (var browser = new Browser(exe,profile)) {
                string session = browser.Session();
                Check(session.Contains("SAPISID="+value) && session.Contains("PREF=guest") && !session.Contains("other"));
            }
            SignIn.Erase(profile);
            Check(!Directory.Exists(profile));
            Console.WriteLine("Passed session hand-over from "+Path.GetFileName(exe)+" and profile removal");
        } finally { SignIn.Erase(dir); }
    }
}
