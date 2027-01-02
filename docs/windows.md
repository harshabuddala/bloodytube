# BloodyTube para Windows

O port compila a interface Blood original para Windows x64. A pasta portátil contém o executável, as DLLs do FFmpeg e os recursos em `assets`. Mantenha esses arquivos juntos.

## Executar

Abra `BloodyTube.exe` dentro da pasta extraída. O aplicativo usa a GPU e os dispositivos de áudio disponíveis no Windows. As preferências ficam em `%LOCALAPPDATA%\BloodyTube`.

## Compilar

Instale Blood 0.0.29, LLVM/Clang 16 ou posterior e Visual Studio 2022 Build Tools com a carga de trabalho C++ e Windows SDK. Disponibilize `blood.exe` no PATH.

No PowerShell, na raiz do repositório

```powershell
& .\scripts\package-windows.ps1
```

O script baixa e verifica o FFmpeg LGPL fixado por SHA-256. A saída padrão é `out\BloodyTube-windows-x64`. Se a pasta já existir, escolha outra com `-OutputDirectory`.

## Verificação

Para verificar a renderização headless com o pacote compilado, na raiz do repositório

```powershell
& .\out\BloodyTube-windows-x64\BloodyTube.exe --shot out\windows-smoke home
```

O teste gera `out\windows-smoke\home.png`. O adaptador de áudio também possui um teste C em `scripts\windows-audio-test.c`.

No terminal de desenvolvimento C++ com Clang no PATH

```powershell
clang -std=c17 -I packages/audio/c scripts/windows-audio-test.c packages/audio/c/sink_windows.c -o out/windows-audio-test.exe -lwinmm
& .\out\windows-audio-test.exe
```

## Limitações desta versão

O port inclui reprodução de áudio via WinMM e decodificação de vídeo por software. Os controles de mídia do sistema, o atualizador e o desbloqueio de streams Premium ainda não estão disponíveis. A aceleração de vídeo específica do macOS também não está disponível.

As bibliotecas e os avisos de licença do FFmpeg acompanham o pacote. Consulte também `LICENSE`, `THIRD-PARTY.md` e `assets\licenses`.

## Entrar com Google

Clique na conta na barra lateral e escolha entrar. Uma janela solicita o ID de um cliente OAuth do tipo **Aplicativo para computador** no Google Cloud, com a YouTube Data API v3 habilitada. Se o Google fornecer um segredo de cliente, informe-o também. Configure a tela de consentimento e, se o aplicativo estiver em teste, inclua sua conta entre os usuários de teste. Use seu próprio projeto Google Cloud.

O login abre o navegador padrão e usa OAuth com PKCE e retorno local em `127.0.0.1`. A senha é inserida somente no Google. O token de atualização é protegido pelo DPAPI do usuário em `%LOCALAPPDATA%\BloodyTube\google-oauth.dat`. Sair da conta remove a sessão local. A autorização solicitada é somente leitura.

Neste port, a sessão OAuth identifica o canal. A navegação e a reprodução públicas continuam como convidado. A biblioteca pessoal, músicas curtidas, inscrições e alterações de conta ainda não foram integradas à API oficial. O login não habilita reprodução Premium. O login interativo exige um cliente Google válido e não foi verificado com uma conta real.