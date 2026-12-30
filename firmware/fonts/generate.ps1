# Erzeugt die LVGL-Schriften für die Anzeige aus Montserrat und Plus Jakarta Sans (OFL, fonts/src).
# Braucht Node.js (npx lädt lv_font_conv beim ersten Aufruf aus npm).
# Aufruf: powershell -File firmware\fonts\generate.ps1   (aus dem Projektordner)
#        & firmware\fonts\generate.ps1 -Only td_font_speed   (einzelne, aus PowerShell)
# Ergebnis: firmware/main/fonts/td_font_*.c  (liegen im Flash, kosten kein RAM)

param([string[]]$Only = @())

$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$src  = Join-Path $here 'src'
$out  = Join-Path (Split-Path -Parent $here) 'main\fonts'
New-Item -ItemType Directory -Force $out | Out-Null

# Text: ASCII, Grad, deutsche Umlaute, Pfeil-freie Satzzeichen
$textRange = '0x20-0x7E,0xB0,0xC4,0xD6,0xDC,0xDF,0xE4,0xF6,0xFC,0x2009,0x2013'

$fonts = @(
    # Name                 Datei                    Größe  Zeichen
    # Tacho: Plus Jakarta Sans mit gleich breiten Ziffern, A/B = schmale 1/2, auf 85 % der
    # Breite gestaucht und dafür größer (make_tnum.py)
    @{ n='td_font_speed';  f='PlusJakartaSans-SemiBold-tnum-cond.ttf'; s=348; sym='0123456789-AB' },
    # Werte mit Symbol davor (Leistung, Verbrauch, Temperaturen): dieselbe schmale Schrift,
    # value_s = 70 % für die Nachkommastelle des Verbrauchs
    @{ n='td_font_value';  f='PlusJakartaSans-SemiBold-tnum-cond.ttf'; s=110; sym='0123456789-,°' },
    @{ n='td_font_value_s'; f='PlusJakartaSans-SemiBold-tnum-cond.ttf'; s=77; sym='0123456789-,' },
    # Anzeige "Fahrt": Zahl in der Mitte der Skala (Seite 2, kleiner mit Spurlinien), Beschriftung
    # der Skala
    @{ n='td_font_dial';   f='PlusJakartaSans-SemiBold-tnum-cond.ttf'; s=123; sym='0123456789-AB' },
    @{ n='td_font_dial_s'; f='PlusJakartaSans-SemiBold-tnum-cond.ttf'; s=87;  sym='0123456789-AB' },
    @{ n='td_font_scale';  f='PlusJakartaSans-SemiBold-tnum-cond.ttf'; s=34;  sym='0123456789' },
    # Anzeige "Leistung" Seite 1: Zahl in den Schildern (groß und klein)
    @{ n='td_font_limit';  f='PlusJakartaSans-SemiBold-tnum.ttf'; s=120; sym='0123456789' },
    @{ n='td_font_limit_s'; f='PlusJakartaSans-SemiBold-tnum.ttf'; s=75; sym='0123456789' },
    # Anzeige "Fahrt" Seite 1: Tempolimit und Wunschgeschwindigkeit über der Zahl ("--" unbekannt)
    @{ n='td_font_sign';   f='PlusJakartaSans-SemiBold-tnum.ttf'; s=61; sym='0123456789-' },
    @{ n='td_font_clock';  f='Montserrat-SemiBold.ttf'; s=120; sym='0123456789:-' },
    @{ n='td_font_num48';  f='Montserrat-SemiBold.ttf'; s=56;  sym='0123456789:-,.' },
    @{ n='td_font_text28'; f='Montserrat-Medium.ttf';   s=28;  r=$textRange },
    @{ n='td_font_text20'; f='Montserrat-Medium.ttf';   s=20;  r=$textRange }
)

foreach ($ft in $fonts) {
    if ($Only -and $Only -notcontains $ft.n) { continue }
    $cliArgs = @('--yes', 'lv_font_conv@1.5.3', '--no-compress', '--no-prefilter', '--bpp', '4',
                 '--size', $ft.s, '--format', 'lvgl', '--lv-include', 'lvgl.h',
                 '--font', (Join-Path $src $ft.f))
    if ($ft.sym) { $cliArgs += @('--symbols', $ft.sym) } else { $cliArgs += @('-r', $ft.r) }
    $cliArgs += @('-o', (Join-Path $out "$($ft.n).c"), '--lv-font-name', $ft.n)
    Write-Host "lv_font_conv -> $($ft.n) ($($ft.s) px)"
    & npx @cliArgs
    if ($LASTEXITCODE -ne 0) { throw "lv_font_conv fehlgeschlagen für $($ft.n)" }
}
Write-Host "Fertig: $out"
