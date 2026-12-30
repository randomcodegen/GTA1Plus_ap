# Stellt das Paket zum Weitergeben zusammen: dist\GTA1Plus (Ordnerstruktur wie im Spielordner) und dist\GTA1Plus.zip.
# + dist\gta1.apworld for Archipelago
# Vorher Release|x86 bauen.
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$dist = Join-Path $root "dist"
$pkg = Join-Path $dist "GTA1Plus"

$files = @{
    "Release\Loader\dsound.dll"                    = "dsound.dll"
    "Release\GTA1Plus\GTA1Plus.asi"                = "scripts\GTA1Plus.asi"
    "Release\GTA1Plus\GTA1Plus_PlayerColors.png"   = "scripts\GTA1Plus_PlayerColors.png"
    "README.md"                                    = "README.txt"
    "third_party\LICENSES.txt"                    = "scripts\GTA1Plus_licenses.txt"
}

# Nur die Dateien ersetzen: der Ordner selbst ist oft im Explorer geöffnet und lässt sich dann nicht löschen
if (Test-Path $pkg) { Get-ChildItem $pkg -Recurse -File | Remove-Item -Force }
New-Item -ItemType Directory -Force (Join-Path $pkg "scripts") | Out-Null
foreach ($src in $files.Keys) {
    $from = Join-Path $root $src
    if (-not (Test-Path $from)) { throw "Fehlt: $src (Release|x86 gebaut?)" }
    Copy-Item $from (Join-Path $pkg $files[$src])
}

$zip = Join-Path $dist "GTA1Plus.zip"
if (Test-Path $zip) { Remove-Item $zip -Force }
Compress-Archive -Path (Join-Path $pkg "*") -DestinationPath $zip   # extract straight into the game folder
Get-ChildItem $pkg -Recurse -File | ForEach-Object { "{0,-40} {1,10:N0} Byte" -f $_.FullName.Substring($pkg.Length + 1), $_.Length }
"Paket: $zip"

# create apworld zip
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$world = Join-Path $root "apworld\gta1"
$apworld = Join-Path $dist "gta1.apworld"
if (Test-Path $apworld) { Remove-Item $apworld -Force }
$archive = [System.IO.Compression.ZipFile]::Open($apworld, "Create")
try {
    Get-ChildItem $world -Recurse -File | Where-Object { $_.FullName -notmatch "__pycache__" } | ForEach-Object {
        $name = "gta1/" + $_.FullName.Substring($world.Length + 1).Replace("\", "/")
        [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $_.FullName, $name) | Out-Null
    }
} finally { $archive.Dispose() }
"apworld: $apworld"
