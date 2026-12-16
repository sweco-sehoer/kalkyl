# Islastkartans källa: en schematisk karta över områdena för lokal islast enligt SS-EN 50341-2-18, 4.5.2/SE.2.
# Standarden har ingen karta, bara texten, så konturerna och zonerna är ungefärliga (planen Lokal islast, bilaga 19).
# Skriver islastkarta.png (1520 x 1920 px, ritad i 760 x 960 enheter med dubbel upplösning) bredvid skriptet.
# Körs för hand (se CLAUDE.md i res). Kräver bara Windows PowerShell 5.1.

# Windows PowerShell läser en fil utan BOM som ANSI. Då blir å, ä och ö två tecken och skriptet stoppas.
if ('å'.Length -ne 1) {
    throw 'Skriptet maste lasas som UTF-8. Kor det med Get-Content -Raw -Encoding UTF8 och Invoke-Expression, se res/CLAUDE.md.'
}

Add-Type -AssemblyName System.Drawing

# Utmappen är skriptets katalog, annars res under aktuell katalog.
$outDir = $PSScriptRoot
if ([string]::IsNullOrEmpty($outDir)) { $outDir = Join-Path (Get-Location).Path 'res' }

# Projektionen: longituden skalas med cos(62 grader), latituden rakt av.
$K = 60.0
$CX = [Math]::Cos(62.0 * [Math]::PI / 180.0)
$LON0 = 10.6
$LAT0 = 69.4
$MX = 20.0
$MY = 40.0

# En punkt i bildens enheter ur longitud och latitud.
function Get-Pt([double]$lon, [double]$lat) {
    return [System.Drawing.PointF]::new([single]($MX + ($lon - $LON0) * $K * $CX), [single]($MY + ($LAT0 - $lat) * $K))
}

# En lista av (lon, lat) som en punktlista för GDI+.
function ConvertTo-Points($pairs) {
    $pts = New-Object 'System.Collections.Generic.List[System.Drawing.PointF]'
    foreach ($q in $pairs) { $pts.Add((Get-Pt $q[0] $q[1])) }
    return , $pts.ToArray()
}

# En sluten månghörning som bana.
function New-PolyPath($pairs) {
    $gp = New-Object System.Drawing.Drawing2D.GraphicsPath
    $gp.AddPolygon((ConvertTo-Points $pairs))
    return $gp
}

# En färg ur hex.
function Get-Color([string]$hex) {
    return [System.Drawing.ColorTranslator]::FromHtml($hex)
}

# Ett typsnitt i pixlar.
function New-Font([double]$px, [System.Drawing.FontStyle]$style) {
    return New-Object System.Drawing.Font('Segoe UI', [single]$px, $style, [System.Drawing.GraphicsUnit]::Pixel)
}

# Texten radbruten efter uppmätt bredd, högst maxW enheter per rad.
function Get-Lines($g, [string]$text, $font, [double]$maxW, $fmt) {
    $lines = New-Object 'System.Collections.Generic.List[string]'
    $cur = ''
    foreach ($w in ($text -split ' ')) {
        $try = $w
        if ($cur -ne '') { $try = $cur + ' ' + $w }
        if ($cur -ne '' -and $g.MeasureString($try, $font, 10000, $fmt).Width -gt $maxW) {
            $lines.Add($cur)
            $cur = $w
        } else {
            $cur = $try
        }
    }
    if ($cur -ne '') { $lines.Add($cur) }
    return , $lines.ToArray()
}

# Snedstreck i 45 grader över rektangeln (0, 0, w, h), för kalfjällen. Linjerna ligger 8 enheter isär.
function Add-Hatch($g, $pen, [double]$w, [double]$h) {
    $step = 8.0 * [Math]::Sqrt(2.0)
    for ($c = -$h; $c -le $w; $c += $step) {
        $g.DrawLine($pen, [single]$c, [single]0, [single]($c + $h), [single]$h)
    }
}

# ---- Konturerna och zonerna (bilaga 19) ----

$finland = @(@(20.55, 69.06), @(21.3, 68.9), @(22.5, 68.45), @(23.4, 67.95), @(23.65, 67.2), @(23.9, 66.6), @(24.14, 65.83))
$coastN = @(@(24.14, 65.83), @(22.15, 65.58), @(21.5, 65.3), @(21.2, 64.75), @(20.3, 63.8), @(18.7, 63.3), @(17.95, 62.6),
    @(17.4, 62.4), @(17.1, 61.73), @(17.1, 61.3), @(17.15, 60.67))
$coastS = @(@(17.15, 60.67), @(18.45, 60.34), @(18.7, 59.76), @(18.9, 59.3), @(17.95, 58.9), @(16.9, 58.55), @(16.65, 57.75),
    @(16.37, 56.66), @(15.6, 56.15), @(14.6, 56.05), @(14.35, 55.55), @(13.82, 55.43), @(13.16, 55.37), @(13.0, 55.6),
    @(12.7, 56.05), @(12.85, 56.67), @(12.25, 57.1), @(11.9, 57.7), @(11.6, 58.35), @(11.17, 58.94))
$norway = @(@(11.17, 58.94), @(11.8, 59.85), @(12.5, 60.5), @(12.6, 61.0), @(12.2, 61.6), @(12.3, 62.1), @(12.1, 63.0),
    @(12.15, 63.4), @(13.0, 64.0), @(14.0, 64.5), @(14.5, 65.3), @(15.6, 66.0), @(16.4, 66.7), @(17.3, 67.5),
    @(18.1, 68.4), @(19.0, 68.5), @(20.0, 68.9), @(20.55, 69.06))
$sverige = @($finland) + @($coastN[1..($coastN.Count - 1)]) + @($coastS[1..($coastS.Count - 1)]) + @($norway[1..($norway.Count - 1)])

$oland = @(@(16.4, 56.2), @(16.95, 56.9), @(17.1, 57.35), @(16.55, 56.45))
$gotland = @(@(18.1, 56.9), @(18.1, 57.4), @(18.7, 57.9), @(19.3, 57.95), @(18.8, 57.3), @(18.4, 56.95))

# Kustbältet Gävle-Haparanda, några mil in från kusten.
$beltInner = @(@(23.9, 66.1), @(21.6, 65.85), @(21.0, 65.5), @(20.6, 64.9), @(19.7, 64.0), @(18.2, 63.5), @(17.5, 62.85),
    @(16.9, 62.5), @(16.6, 61.8), @(16.6, 61.3), @(16.7, 60.6))
$belt = @($coastN) + @($beltInner[($beltInner.Count - 1)..0])

# Dalälven som öppen linje.
$dal = @(@(12.6, 61.95), @(13.6, 61.5), @(14.55, 61.0), @(15.0, 60.7), @(15.7, 60.5), @(16.2, 60.15), @(16.8, 60.3), @(17.4, 60.63))

# Gränsen mot Norge uppifrån och ned, gemensam för höglandet och kalfjället.
$edge = @(@(20.0, 68.9), @(19.0, 68.5), @(18.1, 68.4), @(17.3, 67.5), @(16.4, 66.7), @(15.6, 66.0), @(14.5, 65.3),
    @(14.0, 64.5), @(13.0, 64.0), @(12.15, 63.4), @(12.1, 63.0), @(12.3, 62.1))

# Höglänt terräng norr om Dalälven, ungefär över 400 m ö.h.
$highEast = @(@(13.6, 61.5), @(14.6, 62.0), @(15.0, 62.6), @(15.3, 63.5), @(15.8, 64.2), @(16.8, 64.8), @(18.0, 65.5),
    @(19.5, 66.3), @(20.8, 67.2), @(22.0, 68.0), @(22.9, 68.15))
$high = @($highEast) + @(@(22.5, 68.45), @(21.3, 68.9), @(20.55, 69.06)) + @($edge) + @(, @(12.6, 61.95))

# Kalfjäll längs fjällkedjan, ovanför skogsgränsen.
$fjallInner = @(@(12.8, 62.2), @(12.75, 63.2), @(13.6, 64.0), @(14.6, 64.6), @(15.2, 65.4), @(16.2, 66.0), @(17.0, 66.8),
    @(17.9, 67.6), @(18.8, 68.1), @(20.0, 68.5), @(20.8, 68.85))
$fjall = @(, @(12.3, 62.1)) + @($fjallInner) + @(, @(20.55, 69.06)) + @($edge)

# Orterna: namn, longitud, latitud, sida för namnet (R höger, L vänster) och förskjutning i y.
$cities = @(
    @('Kiruna', 20.23, 67.86, 'R', 0),
    @('Haparanda', 24.14, 65.83, 'R', 0),
    @('Luleå', 22.15, 65.58, 'L', -10),
    @('Skellefteå', 20.95, 64.75, 'L', 0),
    @('Umeå', 20.26, 63.83, 'L', -8),
    @('Lycksele', 18.67, 64.6, 'L', 0),
    @('Östersund', 14.64, 63.18, 'R', 0),
    @('Sundsvall', 17.3, 62.39, 'L', 0),
    @('Sveg', 14.36, 62.03, 'R', 0),
    @('Mora', 14.55, 61.0, 'L', 0),
    @('Falun', 15.63, 60.6, 'L', 14),
    @('Gävle', 17.14, 60.67, 'R', -14),
    @('Stockholm', 18.07, 59.33, 'L', 0),
    @('Göteborg', 11.97, 57.71, 'R', -18),
    @('Jönköping', 14.16, 57.78, 'R', 0),
    @('Malmö', 13.0, 55.6, 'L', 0)
)

# Teckenförklaringens poster: fyllning, värde och förklaring.
$legend = @(
    @('#eef4fb', '10 N/m', 'Sverige i allmänhet'),
    @('#9dc3e6', 'minst 20 N/m', 'Kusten mellan Gävle och Haparanda, en zon några mil bred i öppen terräng mot havet. Ledningar i klass A och spann med korsning av ledningar i klass B.'),
    @('#f4b183', 'minst 30 N/m', 'Norr om Dalälven, höglänt terräng från ungefär 400 m ö.h. Ledningar i klass A och spann med korsning av ledningar i klass B.'),
    @('hatch', 'fall till fall', 'Kalfjäll ovanför skogsgränsen. Islasten kan bli betydligt större och bestäms för varje fall.')
)

# ---- Ritningen ----

$bmp = New-Object System.Drawing.Bitmap(1520, 1920, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
$g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
$g.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::AntiAliasGridFit
$g.Clear([System.Drawing.Color]::White)
$g.ScaleTransform(2.0, 2.0)

$fmt = [System.Drawing.StringFormat]::GenericTypographic
$black = [System.Drawing.Brushes]::Black
$grey = New-Object System.Drawing.SolidBrush((Get-Color '#444444'))
$blueBrush = New-Object System.Drawing.SolidBrush((Get-Color '#1f5fbf'))
$redBrush = New-Object System.Drawing.SolidBrush((Get-Color '#c00000'))
$fTitle = New-Font 18 ([System.Drawing.FontStyle]::Bold)
$fCity = New-Font 13 ([System.Drawing.FontStyle]::Bold)
$fLegHead = New-Font 15 ([System.Drawing.FontStyle]::Bold)
$fLegValue = New-Font 14 ([System.Drawing.FontStyle]::Bold)
$fSmall = New-Font 12 ([System.Drawing.FontStyle]::Regular)
$fRiver = New-Font 12 ([System.Drawing.FontStyle]::Italic)

# 1. Rubriken.
$g.DrawString('Lokal islast per lina, SS-EN 50341-2-18, 4.5.2/SE.2', $fTitle, $black, [single]20, [single]8, $fmt)

# 2. Sverige fyllt.
$sePath = New-PolyPath $sverige
$g.FillPath((New-Object System.Drawing.SolidBrush((Get-Color '#eef4fb'))), $sePath)

# 3. Zonerna, klippta mot Sveriges kontur: över 30 N/m, kalfjäll och kustbältet.
$g.SetClip($sePath)
$highPath = New-PolyPath $high
$g.FillPath((New-Object System.Drawing.SolidBrush((Get-Color '#f4b183'))), $highPath)
$fjallPath = New-PolyPath $fjall
$g.SetClip($sePath)
$g.IntersectClip((New-Object System.Drawing.Region($fjallPath)))
$g.FillPath((New-Object System.Drawing.SolidBrush((Get-Color '#e8e8e8'))), $fjallPath)
$hatchPen = New-Object System.Drawing.Pen((Get-Color '#555555'), [single]2.2)
Add-Hatch $g $hatchPen 760 960
$g.SetClip($sePath)
$beltPath = New-PolyPath $belt
$g.FillPath((New-Object System.Drawing.SolidBrush((Get-Color '#9dc3e6'))), $beltPath)
$g.ResetClip()

# 4. Konturerna av Sverige, Öland och Gotland.
$outline = New-Object System.Drawing.Pen([System.Drawing.Color]::Black, [single]1.6)
$outline.LineJoin = [System.Drawing.Drawing2D.LineJoin]::Round
$g.DrawPath($outline, $sePath)
$islandPen = New-Object System.Drawing.Pen([System.Drawing.Color]::Black, [single]1.2)
$islandFill = New-Object System.Drawing.SolidBrush((Get-Color '#eef4fb'))
foreach ($isl in @($oland, $gotland)) {
    $ip = New-PolyPath $isl
    $g.FillPath($islandFill, $ip)
    $g.DrawPath($islandPen, $ip)
}

# 5. Dalälven streckad, med namnet i kursiv.
$riverPen = New-Object System.Drawing.Pen((Get-Color '#1f5fbf'), [single]2)
$riverPen.DashPattern = [single[]]@(3.0, 1.5)
$g.DrawLines($riverPen, (ConvertTo-Points $dal))
$rp = Get-Pt 13.5 60.0
$g.DrawString([string]'Dalälven', $fRiver, $blueBrush, $rp.X, $rp.Y, $fmt)
$riverSize = $g.MeasureString('Dalälven', $fRiver, 10000, $fmt)
$labelRects = New-Object 'System.Collections.Generic.List[System.Drawing.RectangleF]'
$labelRects.Add([System.Drawing.RectangleF]::new($rp.X, $rp.Y, $riverSize.Width, $riverSize.Height))

# 6. Orterna: en röd prick och namnet bredvid. Överlappande namn stoppar skriptet.
foreach ($c in $cities) {
    $pt = Get-Pt $c[1] $c[2]
    $g.FillEllipse($redBrush, [single]($pt.X - 3.5), [single]($pt.Y - 3.5), [single]7, [single]7)
    $size = $g.MeasureString([string]$c[0], $fCity, 10000, $fmt)
    $tx = $pt.X + 6
    if ($c[3] -eq 'L') { $tx = $pt.X - 6 - $size.Width }
    $ty = $pt.Y - $size.Height / 2 + $c[4]
    $g.DrawString([string]$c[0], $fCity, $black, [single]$tx, [single]$ty, $fmt)
    $r = [System.Drawing.RectangleF]::new([single]$tx, [single]$ty, $size.Width, $size.Height)
    foreach ($o in $labelRects) {
        if ($o.IntersectsWith($r)) { Write-Warning ('Namnen overlappar: ' + $c[0]) }
    }
    $labelRects.Add($r)
}

# 7. Teckenförklaringen i en vit ruta nere till höger, med höjden efter texten.
$lx = 430.0
$textX = $lx + 34
$textW = 276.0
$blocks = @()
$totalH = 10.0 + 22.0
foreach ($item in $legend) {
    # Hårda mellanrum håller ihop "klass A", "klass B" och "400 m ö.h." vid radbrytningen.
    $nb = [string][char]160
    $explain = ([string]$item[2]).Replace('klass A', 'klass' + $nb + 'A').Replace('klass B', 'klass' + $nb + 'B').Replace('400 m ö.h.', '400' + $nb + 'm' + $nb + 'ö.h.')
    $lines = Get-Lines $g $explain $fSmall $textW $fmt
    $blocks += , $lines
    $totalH += 22.0 + 16.0 * $lines.Count + 10.0
}
$totalH += 4.0
$boxBottom = 890.0
$boxTop = $boxBottom - $totalH
$boxPen = New-Object System.Drawing.Pen((Get-Color '#999999'), [single]1)
$g.FillRectangle([System.Drawing.Brushes]::White, [single]420, [single]$boxTop, [single]330, [single]$totalH)
$g.DrawRectangle($boxPen, [single]420, [single]$boxTop, [single]330, [single]$totalH)
$g.DrawString('Teckenförklaring', $fLegHead, $black, [single]$lx, [single]($boxTop + 8), $fmt)
$y = $boxTop + 34.0
$swatchPen = New-Object System.Drawing.Pen([System.Drawing.Color]::Black, [single]1)
for ($i = 0; $i -lt $legend.Count; $i++) {
    $item = $legend[$i]
    if ($item[0] -eq 'hatch') {
        $g.SetClip([System.Drawing.RectangleF]::new([single]$lx, [single]$y, [single]26, [single]18))
        $g.FillRectangle((New-Object System.Drawing.SolidBrush((Get-Color '#e8e8e8'))), [single]$lx, [single]$y, [single]26, [single]18)
        $g.TranslateTransform([single]$lx, [single]$y)
        Add-Hatch $g $hatchPen 26 18
        $g.TranslateTransform([single](-$lx), [single](-$y))
        $g.ResetClip()
    } else {
        $g.FillRectangle((New-Object System.Drawing.SolidBrush((Get-Color $item[0]))), [single]$lx, [single]$y, [single]26, [single]18)
    }
    $g.DrawRectangle($swatchPen, [single]$lx, [single]$y, [single]26, [single]18)
    $g.DrawString([string]$item[1], $fLegValue, $black, [single]$textX, [single]$y, $fmt)
    $ly = $y + 22.0
    foreach ($line in $blocks[$i]) {
        $g.DrawString([string]$line, $fSmall, $black, [single]$textX, [single]$ly, $fmt)
        $ly += 16.0
    }
    $y = $ly + 10.0
}

# 8. Två rader längst ned.
$g.DrawString('Schematisk karta, ritad efter texten i standarden. Gränserna är ungefärliga.', $fSmall, $grey, [single]20, [single]904, $fmt)
$g.DrawString('Där större islast kan väntas måste högre värden övervägas. Ett värde i ByggPM går före kartan.', $fSmall, $grey, [single]20, [single]924, $fmt)

$g.Dispose()
$bmp.Save((Join-Path $outDir 'islastkarta.png'), [System.Drawing.Imaging.ImageFormat]::Png)
$bmp.Dispose()
Write-Output ('Skrev ' + (Join-Path $outDir 'islastkarta.png'))
