using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Pipes;
using System.Text;
using System.Threading;
using System.Web.Script.Serialization;
using Map = System.Collections.Generic.Dictionary<string,object>;

// Opens the sign-in profile without a window and talks to it over private pipes.
// No debugging port is opened, so other programs cannot connect.
internal sealed class Browser : IDisposable {
    static readonly JavaScriptSerializer Json = new JavaScriptSerializer { MaxJsonLength=16<<20 };
    readonly AnonymousPipeServerStream ask = new AnonymousPipeServerStream(PipeDirection.Out,HandleInheritability.Inheritable);
    readonly AnonymousPipeServerStream answer = new AnonymousPipeServerStream(PipeDirection.In,HandleInheritability.Inheritable);
    readonly Process process;
    readonly Timer limit;
    int turn;

    internal static string Flags(string profile) {
        return "--user-data-dir=\""+profile+"\" --no-first-run --no-default-browser-check --disable-background-mode --disable-sync --disable-extensions";
    }

    internal Browser(string exe, string profile) {
        process = Process.Start(new ProcessStartInfo(exe, Flags(profile)+" --headless=new --remote-debugging-pipe --remote-debugging-io-pipes="
            +ask.GetClientHandleAsString()+","+answer.GetClientHandleAsString()+" about:blank") { UseShellExecute=false });
        ask.DisposeLocalCopyOfClientHandle();
        answer.DisposeLocalCopyOfClientHandle();
        // Ending the process closes the pipe, which ends a blocked read.
        limit = new Timer(_ => End(),null,30000,Timeout.Infinite);
    }

    void End() {
        try { process.Kill(); } catch (Exception) {}
    }

    internal Map Call(string method, object parameters) {
        int id = ++turn;
        byte[] request = Encoding.UTF8.GetBytes(Json.Serialize(new Map{{"id",id},{"method",method},{"params",parameters}})+"\0");
        ask.Write(request,0,request.Length);
        while (true) {
            var message = new MemoryStream();
            for (int b; (b=answer.ReadByte())!=0;) {
                if (b<0) throw new EndOfStreamException();
                message.WriteByte((byte)b);
            }
            var reply = Json.Deserialize<Map>(Encoding.UTF8.GetString(message.ToArray()));
            object found;
            if (!reply.TryGetValue("id",out found) || !id.Equals(found)) continue;
            if (!reply.TryGetValue("result",out found)) throw new InvalidDataException();
            return (Map)found;
        }
    }

    // Empty when nobody signed in.
    internal string Session() {
        var pairs = new List<string>();
        bool signedIn = false;
        foreach (Map cookie in (IEnumerable)Call("Storage.getCookies",new Map())["cookies"]) {
            string domain = (string)cookie["domain"], name = (string)cookie["name"];
            if (domain!="youtube.com" && !domain.EndsWith(".youtube.com")) continue;
            pairs.Add(name+"="+cookie["value"]);
            signedIn |= name=="SAPISID";
        }
        return signedIn ? String.Join("; ",pairs) : "";
    }

    public void Dispose() {
        try { Call("Browser.close",new Map()); } catch (IOException) {}
        if (!process.WaitForExit(10000)) { End(); process.WaitForExit(5000); }
        limit.Dispose(); ask.Dispose(); answer.Dispose(); process.Dispose();
    }
}
