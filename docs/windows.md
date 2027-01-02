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

O port inclui reprodução de áudio via WinMM e decodificação de vídeo por software. O login de conta, os controles de mídia do sistema e o atualizador ainda não têm auxiliares Windows. A versão funciona como convidado. O desbloqueio de streams Premium e a aceleração de vídeo específica do macOS também não estão disponíveis.

As bibliotecas e os avisos de licença do FFmpeg acompanham o pacote. Consulte também `LICENSE`, `THIRD-PARTY.md` e `assets\licenses`.
