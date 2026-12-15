$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$fontDir = Join-Path $root 'fonts'
$tmp = Join-Path $env:TEMP 'asmbolt-lilex.zip'
$url = 'https://github.com/mishamyrt/Lilex/releases/download/2.630/Lilex.zip'
New-Item -ItemType Directory -Force -Path $fontDir | Out-Null
Write-Host 'Downloading Lilex 2.630 from the official GitHub release...' -ForegroundColor Cyan
Invoke-WebRequest -Uri $url -OutFile $tmp
$extract = Join-Path $env:TEMP 'asmbolt-lilex-extract'
if (Test-Path $extract) { Remove-Item $extract -Recurse -Force }
Expand-Archive -Path $tmp -DestinationPath $extract -Force
$fonts = Get-ChildItem -Path $extract -Recurse -File | Where-Object { $_.Extension -in '.ttf', '.otf' }
if (-not $fonts) { throw 'The release archive did not contain TTF or OTF font files.' }
foreach ($font in $fonts) { Copy-Item $font.FullName -Destination $fontDir -Force }
# Also place the font beside any already-built executable (Qt Creator build folders).
Get-ChildItem -Path $root -Filter 'ASMBolt.exe' -File -Recurse -ErrorAction SilentlyContinue | ForEach-Object {
    $appFonts = Join-Path $_.DirectoryName 'fonts'
    New-Item -ItemType Directory -Force -Path $appFonts | Out-Null
    Get-ChildItem -Path $fontDir -File | Copy-Item -Destination $appFonts -Force
}
Remove-Item $tmp -Force -ErrorAction SilentlyContinue
Remove-Item $extract -Recurse -Force -ErrorAction SilentlyContinue
Write-Host "Installed $($fonts.Count) Lilex font file(s) into $fontDir" -ForegroundColor Green
Write-Host 'Close and restart ASM Bolt. Select Lilex in Settings if it is not selected automatically.' -ForegroundColor Yellow
