param([switch] $Collaudo)

$compiler = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
if (-not (Test-Path -LiteralPath $compiler)) {
    $compiler = Join-Path $env:WINDIR 'Microsoft.NET\Framework\v4.0.30319\csc.exe'
}
if (-not (Test-Path -LiteralPath $compiler)) { throw 'Compilatore C# di .NET Framework non trovato.' }

$target = '/target:winexe'
$output = '/out:Samsung-SMT-Telecomando.exe'
if ($Collaudo) {
    $target = '/target:exe'
    $output = '/out:Samsung-SMT-Collaudo.exe'
}
Push-Location -LiteralPath $PSScriptRoot
try {
    $models = 'SMT-i5210S', 'SMT-i5220S', 'SMT-i5230'
    $release = 'P32'
    $resources = foreach ($model in $models) {
        $relative = "../../server_upgrade_SCME/porting-serie/$model-SCME-V02.90$release-Yeastar-Telecomando.zip"
        if (-not (Test-Path -LiteralPath $relative -PathType Leaf)) { throw "Pacchetto $release mancante per $model." }
        $package = (Resolve-Path -LiteralPath $relative).Path
        "/resource:$package,SamsungSmt.Firmware.$model.zip"
        $relative = "../../server_upgrade_SCME/porting-serie/$model-SCME-V02.90-fabbrica.zip"
        if (-not (Test-Path -LiteralPath $relative -PathType Leaf)) { throw "Pacchetto Samsung di fabbrica mancante per $model." }
        $package = (Resolve-Path -LiteralPath $relative).Path
        "/resource:$package,SamsungSmt.Factory.$model.zip"
    }
    & $compiler /nologo $target /optimize+ /utf8output $output /win32icon:samsung-smt.ico /r:System.Drawing.dll /r:System.Windows.Forms.dll /r:System.IO.Compression.dll /r:System.Xml.Linq.dll @resources Lingua.cs PhoneClient.cs LanDiscovery.cs SamsungSmt.cs FirmwareCatalogue.cs FirmwareServer.cs FirmwareWindow.cs PhoneMaintenanceLogs.cs PhoneLogsWindow.cs
    exit $LASTEXITCODE
} finally {
    Pop-Location
}
