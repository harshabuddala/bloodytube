using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Net;
using System.Net.Http;
using System.Net.Sockets;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Web;
using System.Web.Script.Serialization;
using System.Windows.Forms;

internal sealed class Session {
    public string ClientId { get; set; }
    public string ClientSecret { get; set; }
    public string RefreshToken { get; set; }
}

internal static class SignIn {
    static readonly string Folder = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "BloodyTube");
    static readonly string FilePath = Path.Combine(Folder, "google-oauth.dat");
    static readonly byte[] Entropy = Encoding.UTF8.GetBytes("BloodyTube.GoogleOAuth.v1");
    static readonly JavaScriptSerializer Json = new JavaScriptSerializer();
    [DllImport("kernel32.dll")] static extern IntPtr GetStdHandle(int n);
    [DllImport("kernel32.dll")] static extern uint GetFileType(IntPtr h);
    static string RandomUrl() {
        byte[] bytes = new byte[32];
        using (var rng = RandomNumberGenerator.Create()) rng.GetBytes(bytes);
        return Base64Url(bytes);
    }
    static string Base64Url(byte[] bytes) { return Convert.ToBase64String(bytes).TrimEnd('=').Replace('+','-').Replace('/','_'); }
    static void Reply(string token) {
        // The parent consumes stdout through a pipe. Never print tokens to a terminal.
        IntPtr h = GetStdHandle(-11);
        if (h == IntPtr.Zero || GetFileType(h) != 3) return;
        using (var w = new StreamWriter(Console.OpenStandardOutput(), new UTF8Encoding(false))) { w.Write("oauth:" + token); }
    }
    static Session Load() {
        if (!File.Exists(FilePath)) return null;
        byte[] data = ProtectedData.Unprotect(File.ReadAllBytes(FilePath), Entropy, DataProtectionScope.CurrentUser);
        return Json.Deserialize<Session>(Encoding.UTF8.GetString(data));
    }
    static void Save(Session s) {
        Directory.CreateDirectory(Folder);
        byte[] data = Encoding.UTF8.GetBytes(Json.Serialize(s));
        byte[] protectedData = ProtectedData.Protect(data, Entropy, DataProtectionScope.CurrentUser);
        string temp = FilePath + ".tmp";
        File.WriteAllBytes(temp, protectedData);
        if (File.Exists(FilePath)) File.Replace(temp, FilePath, null); else File.Move(temp, FilePath);
    }
    static async Task<Dictionary<string, object>> Token(Dictionary<string,string> fields) {
        using (var client = new HttpClient()) {
            client.Timeout = TimeSpan.FromSeconds(45);
            using (var response = await client.PostAsync("https://oauth2.googleapis.com/token", new FormUrlEncodedContent(fields))) {
                if (!response.IsSuccessStatusCode) throw new Exception("O Google recusou a autenticação. Confira o cliente OAuth e tente novamente.");
                return Json.Deserialize<Dictionary<string,object>>(await response.Content.ReadAsStringAsync());
            }
        }
    }
    static string Field(Dictionary<string,object> d, string key) { return d.ContainsKey(key) ? Convert.ToString(d[key]) : ""; }
    static async Task<string> Refresh(Session s) {
        var fields = new Dictionary<string,string> { {"client_id",s.ClientId}, {"refresh_token",s.RefreshToken}, {"grant_type","refresh_token"} };
        if (!String.IsNullOrWhiteSpace(s.ClientSecret)) fields.Add("client_secret",s.ClientSecret);
        return Field(await Token(fields), "access_token");
    }
    static async Task<string> Authorize(string id, string secret, Action<string> status) {
        string state = RandomUrl(), verifier = RandomUrl(), challenge;
        using (var sha = SHA256.Create()) challenge = Base64Url(sha.ComputeHash(Encoding.ASCII.GetBytes(verifier)));
        var listener = new TcpListener(IPAddress.Loopback, 0);
        listener.Start();
        try {
            int port = ((IPEndPoint)listener.LocalEndpoint).Port;
            string redirect = "http://127.0.0.1:" + port + "/";
            string url = "https://accounts.google.com/o/oauth2/v2/auth?" +
                "client_id=" + Uri.EscapeDataString(id) + "&redirect_uri=" + Uri.EscapeDataString(redirect) +
                "&response_type=code&scope=" + Uri.EscapeDataString("https://www.googleapis.com/auth/youtube.readonly") +
                "&access_type=offline&prompt=consent&state=" + state + "&code_challenge=" + challenge + "&code_challenge_method=S256";
            Process.Start(new ProcessStartInfo(url) { UseShellExecute = true });
            status("Conclua a autorização no navegador. Esta janela aguardará o retorno.");
            var accept = listener.AcceptTcpClientAsync();
            if (await Task.WhenAny(accept, Task.Delay(TimeSpan.FromMinutes(5))) != accept) throw new Exception("O tempo de login expirou.");
            using (var socket = await accept) {
                socket.ReceiveTimeout = 10000;
                using (var stream = socket.GetStream()) {
                    var reader = new StreamReader(stream, Encoding.ASCII, false, 1024, true);
                    string line = await reader.ReadLineAsync();
                    if (line == null) throw new Exception("Retorno de login inválido.");
                    string[] parts = line.Split(' ');
                    if (parts.Length < 2 || parts[0] != "GET") throw new Exception("Retorno de login inválido.");
                    var uri = new Uri(new Uri(redirect), parts[1]);
                    var query = HttpUtility.ParseQueryString(uri.Query);
                    bool valid = uri.AbsolutePath == "/" && query["state"] == state && !String.IsNullOrEmpty(query["code"]);
                    byte[] reply = Encoding.UTF8.GetBytes(valid ? "Autorização recebida. Você pode fechar esta janela." : "Autorização cancelada ou inválida.");
                    byte[] header = Encoding.ASCII.GetBytes("HTTP/1.1 200 OK\r\nContent-Type: text/plain; charset=utf-8\r\nConnection: close\r\nContent-Length: " + reply.Length + "\r\n\r\n");
                    await stream.WriteAsync(header, 0, header.Length); await stream.WriteAsync(reply, 0, reply.Length);
                    if (!valid) throw new Exception("Autorização cancelada ou retorno inválido.");
                    var fields = new Dictionary<string,string> { {"client_id",id}, {"code",query["code"]}, {"code_verifier",verifier}, {"redirect_uri",redirect}, {"grant_type","authorization_code"} };
                    if (!String.IsNullOrWhiteSpace(secret)) fields.Add("client_secret",secret);
                    var result = await Token(fields);
                    string refresh = Field(result,"refresh_token"), access = Field(result,"access_token");
                    if (String.IsNullOrEmpty(refresh) || String.IsNullOrEmpty(access)) throw new Exception("O Google não retornou uma sessão offline.");
                    Save(new Session { ClientId = id, ClientSecret = secret, RefreshToken = refresh });
                    return access;
                }
            }
        } finally { listener.Stop(); }
    }
    sealed class LoginForm : Form {
        readonly TextBox id = new TextBox(), secret = new TextBox();
        readonly Label status = new Label();
        readonly Button go = new Button();
        public string Access = "";
        public LoginForm() {
            Text = "BloodyTube — Entrar com Google"; ClientSize = new Size(480, 290);
            StartPosition = FormStartPosition.CenterScreen; FormBorderStyle = FormBorderStyle.FixedDialog; MaximizeBox = false;
            try { Icon = System.Drawing.Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            var title = new Label { Text = "Entrar com Google", Font = new Font("Segoe UI", 16, FontStyle.Bold), Left = 20, Top = 15, Width = 430, Height = 35 };
            var help = new Label { Text = "Informe o ID de um cliente OAuth do tipo Aplicativo para computador. A senha é digitada apenas no site do Google.", Left = 20, Top = 55, Width = 435, Height = 42 };
            var lid = new Label { Text = "ID do cliente OAuth", Left = 20, Top = 105, Width = 430 };
            id.SetBounds(20, 125, 438, 25);
            var ls = new Label { Text = "Segredo do cliente (se fornecido pelo Google)", Left = 20, Top = 158, Width = 430 };
            secret.SetBounds(20, 178, 438, 25); secret.UseSystemPasswordChar = true;
            go.Text = "Abrir navegador"; go.SetBounds(320, 218, 138, 30);
            status.SetBounds(20, 253, 438, 35);
            Controls.AddRange(new Control[] {title,help,lid,id,ls,secret,go,status});
            go.Click += async delegate {
                string clientId = id.Text.Trim();
                if (!clientId.EndsWith(".apps.googleusercontent.com", StringComparison.Ordinal)) { status.Text = "Informe um ID de cliente Google válido."; return; }
                go.Enabled = false; id.Enabled = false; secret.Enabled = false;
                try { Access = await Authorize(clientId, secret.Text.Trim(), delegate(string s) { status.Text = s; }); DialogResult = DialogResult.OK; Close(); }
                catch (Exception e) { status.Text = e.Message; go.Enabled = true; id.Enabled = true; secret.Enabled = true; }
            };
            AcceptButton = go;
        }
    }
    [STAThread] static void Main(string[] args) {
        ServicePointManager.SecurityProtocol = SecurityProtocolType.Tls12;
        try {
            string verb = args.Length == 0 ? "signin" : args[0];
            if (verb == "signout") { if (File.Exists(FilePath)) File.Delete(FilePath); return; }
            if (verb == "session") {
                Session s = Load(); if (s != null) { string token = Refresh(s).GetAwaiter().GetResult(); if (!String.IsNullOrEmpty(token)) Reply(token); }
                return;
            }
            if (verb != "signin") return;
            Application.EnableVisualStyles(); Application.SetCompatibleTextRenderingDefault(false);
            using (var form = new LoginForm()) if (form.ShowDialog() == DialogResult.OK && !String.IsNullOrEmpty(form.Access)) Reply(form.Access);
        } catch { /* Failure leaves the app in guest mode. */ }
    }
}
