param([string]$Image, [Parameter(Mandatory=$true)][string]$Icon, [string]$Executable)
$ErrorActionPreference='Stop'
if ($Image) {
Add-Type -AssemblyName System.Drawing
$bitmap=[System.Drawing.Image]::FromFile((Resolve-Path $Image).Path)
try {
    $frames=@()
    foreach ($size in @(16,32,48,64,128,256)) {
        $scaled=New-Object System.Drawing.Bitmap $size,$size
        $graphics=[System.Drawing.Graphics]::FromImage($scaled)
        try {
            $graphics.InterpolationMode=[System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
            $graphics.DrawImage($bitmap,0,0,$size,$size)
            $mem=New-Object System.IO.MemoryStream
            try { $scaled.Save($mem,[System.Drawing.Imaging.ImageFormat]::Png); $frames+=,@($size,$mem.ToArray()) } finally { $mem.Dispose() }
        } finally { $graphics.Dispose(); $scaled.Dispose() }
    }
} finally { $bitmap.Dispose() }
$stream=[IO.File]::Create($Icon)
$writer=New-Object IO.BinaryWriter $stream
try {
    $writer.Write([uint16]0); $writer.Write([uint16]1); $writer.Write([uint16]$frames.Count)
    $offset=6+16*$frames.Count
    foreach ($frame in $frames) {
        $dim=[byte]($frame[0] % 256)
        $writer.Write($dim); $writer.Write($dim); $writer.Write([byte]0); $writer.Write([byte]0)
        $writer.Write([uint16]1); $writer.Write([uint16]32); $writer.Write([uint32]$frame[1].Length); $writer.Write([uint32]$offset)
        $offset+=$frame[1].Length
    }
    foreach ($frame in $frames) { $writer.Write([byte[]]$frame[1]) }
} finally { $writer.Dispose(); $stream.Dispose() }
}
if (!$Executable) { return }
Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class BloodyTubeIconResources {
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)] public static extern IntPtr BeginUpdateResource(string file, bool delete);
    [DllImport("kernel32.dll", SetLastError=true)] public static extern bool UpdateResource(IntPtr h, IntPtr type, IntPtr name, ushort lang, byte[] data, uint size);
    [DllImport("kernel32.dll", SetLastError=true)] public static extern bool EndUpdateResource(IntPtr h, bool discard);
}
'@
$bytes=[IO.File]::ReadAllBytes((Resolve-Path $Icon).Path)
$count=[BitConverter]::ToUInt16($bytes,4)
$handle=[BloodyTubeIconResources]::BeginUpdateResource((Resolve-Path $Executable).Path,$false)
if ($handle -eq [IntPtr]::Zero) { throw 'Não foi possível abrir os recursos do executável.' }
$ok=$false
try {
    $group=New-Object IO.MemoryStream
    $gw=New-Object IO.BinaryWriter $group
    $gw.Write([uint16]0); $gw.Write([uint16]1); $gw.Write([uint16]$count)
    for ($i=0;$i -lt $count;$i++) {
        $entry=6+16*$i; $length=[BitConverter]::ToUInt32($bytes,$entry+8); $offset=[BitConverter]::ToUInt32($bytes,$entry+12)
        $data=New-Object byte[] $length; [Array]::Copy($bytes,$offset,$data,0,$length)
        if (![BloodyTubeIconResources]::UpdateResource($handle,[IntPtr]3,[IntPtr](100+$i),0,$data,$length)) { throw 'Falha ao gravar imagem do ícone.' }
        $gw.Write($bytes,$entry,12); $gw.Write([uint16](100+$i))
    }
    $gw.Flush(); $groupBytes=$group.ToArray(); $gw.Dispose(); $group.Dispose()
    if (![BloodyTubeIconResources]::UpdateResource($handle,[IntPtr]14,[IntPtr]1,0,$groupBytes,[uint32]$groupBytes.Length)) { throw 'Falha ao gravar grupo de ícones.' }
    $ok=$true
} finally {
    if (![BloodyTubeIconResources]::EndUpdateResource($handle,!$ok)) { throw 'Falha ao finalizar recursos do executável.' }
}
