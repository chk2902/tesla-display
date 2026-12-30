# ESP-IDF v5.5.3 in dieser PowerShell bereitstellen, egal wo es installiert ist.
#
#   . .\tools\umgebung.ps1          (mit Punkt, damit die Variablen in der Sitzung bleiben)
#   idf.py --version
#
# Gesucht wird in dieser Reihenfolge:
#   1. IDF_PATH, falls gesetzt (dazu IDF_TOOLS_PATH)
#   2. neben dem Repo: ..\esp-idf-v5.5.3 mit den Werkzeugen in ..\.espressif
#   3. was der Espressif-Installer (EIM) eingetragen hat: C:\Espressif\tools\eim_idf.json
#   4. übliche Ordner: C:\Espressif\frameworks, C:\esp, <Benutzer>\esp, <Benutzer>\.espressif
#
# Nicht export.ps1: Das nimmt "python" aus dem PATH, unter Windows oft nur der Store-Platzhalter.
# Hier wird die Python-Umgebung von ESP-IDF direkt benutzt.
#
# -NurPython gibt nur den Pfad dieser Python-Umgebung aus (für usb_capture.cmd, sie enthält pyserial).
param([switch]$NurPython)

$__eap = $ErrorActionPreference
$ErrorActionPreference = 'Stop'
$__version = '5.5.3'
$__neben = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)   # Ordner, in dem das Repo liegt

function __Get-IdfVersion([string]$pfad) {
    $f = Join-Path $pfad 'tools\cmake\version.cmake'
    if (-not (Test-Path -LiteralPath $f)) { return $null }
    $t = Get-Content -LiteralPath $f -Raw
    (@('MAJOR', 'MINOR', 'PATCH') | ForEach-Object {
        if ($t -match "IDF_VERSION_$_\s+(\d+)") { $Matches[1] } }) -join '.'
}

# Kandidaten: ESP-IDF-Ordner, dazu passend Werkzeugordner und Python (falls bekannt)
$__kand = @()
if ($env:IDF_PATH) { $__kand += @{ idf = $env:IDF_PATH; tools = $env:IDF_TOOLS_PATH; py = $null } }
foreach ($n in "esp-idf-v$__version", 'esp-idf') {
    $__kand += @{ idf = (Join-Path $__neben $n); tools = (Join-Path $__neben '.espressif'); py = $null }
}
$__eim = 'C:\Espressif\tools\eim_idf.json'
if (Test-Path -LiteralPath $__eim) {
    try {
        foreach ($i in (Get-Content -LiteralPath $__eim -Raw | ConvertFrom-Json).idfInstalled) {
            $__kand += @{ idf = $i.path; tools = $i.idfToolsPath; py = $i.python }
        }
    } catch { Write-Warning "$__eim nicht lesbar: $_" }
}
foreach ($p in "C:\Espressif\frameworks\esp-idf-v$__version", "C:\esp\v$__version\esp-idf",
               'C:\esp\esp-idf', "$HOME\esp\esp-idf-v$__version", "$HOME\esp\v$__version\esp-idf",
               "$HOME\esp\esp-idf") {
    $__kand += @{ idf = $p; tools = $null; py = $null }
}

# Nur genau diese Version: mit einer anderen ist das Projekt nicht getestet
$__wahl = $null; $__andere = @()
foreach ($k in $__kand) {
    if (-not $k.idf) { continue }
    $v = __Get-IdfVersion $k.idf
    if (-not $v) { continue }
    if ($v -ne $__version) { $__andere += "$($k.idf) (v$v)"; continue }
    $py = $k.py
    $tools = $k.tools
    if (-not $py -or -not (Test-Path -LiteralPath $py)) {
        $py = $null
        foreach ($t in $k.tools, $env:IDF_TOOLS_PATH, 'C:\Espressif', "$HOME\.espressif") {
            if (-not $t) { continue }
            $venv = Get-ChildItem (Join-Path $t 'python_env') -Directory -ErrorAction SilentlyContinue |
                    Where-Object { $_.Name -like 'idf5.5_py*_env' -and
                                   (Test-Path (Join-Path $_.FullName 'Scripts\python.exe')) } |
                    Select-Object -First 1
            if ($venv) { $py = Join-Path $venv.FullName 'Scripts\python.exe'; $tools = $t; break }
        }
    }
    if ($py -and $tools) { $__wahl = @{ idf = $k.idf; tools = $tools; py = $py }; break }
    $__andere += "$($k.idf) (Werkzeuge fehlen: dort .\install.ps1 esp32s3 starten)"
}
if (-not $__wahl) {
    $ErrorActionPreference = $__eap
    $m = "ESP-IDF v$__version nicht gefunden. Einrichten: docs/software.md, Abschnitt Umgebung."
    if ($__andere) { $m += " Gefunden, aber nicht brauchbar: $($__andere -join '; ')" }
    throw $m
}

if ($NurPython) { $ErrorActionPreference = $__eap; return $__wahl.py }

# Aus Git Bash gestartet (so machen es viele KI-Werkzeuge) lehnt ESP-IDF sonst ab: "MSys/Mingw is not supported"
Remove-Item env:MSYSTEM -ErrorAction SilentlyContinue

$env:IDF_PATH = (Resolve-Path -LiteralPath $__wahl.idf).Path
$env:IDF_TOOLS_PATH = $__wahl.tools
$env:IDF_PYTHON_ENV_PATH = Split-Path -Parent (Split-Path -Parent $__wahl.py)

# Pfade und Variablen der installierten Werkzeuge holen
foreach ($line in (& $__wahl.py "$env:IDF_PATH\tools\idf_tools.py" export --format key-value)) {
    if ($line -match '^([^=]+)=(.*)$') {
        $name = $Matches[1]; $value = $Matches[2]
        if ($name -eq 'PATH') { $value = $value.Replace('%PATH%', $env:PATH).Replace('$PATH', $env:PATH) }
        Set-Item -Path "env:$name" -Value $value
    }
}
$env:PATH = "$(Split-Path -Parent $__wahl.py);$env:IDF_PATH\tools;$env:PATH"

$global:__idf_py = $__wahl.py
# ErrorActionPreference nur hier lokal auf Continue: idf.py schreibt Hinweise nach stderr,
# die Windows PowerShell 5.1 sonst als Fehler wertet.
function global:idf.py {
    $ErrorActionPreference = 'Continue'
    & $global:__idf_py "$env:IDF_PATH\tools\idf.py" @args
}
$ErrorActionPreference = $__eap
Write-Host "ESP-IDF v$__version bereit: $env:IDF_PATH"
