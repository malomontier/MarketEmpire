# Variation temporelle de luminance de deux captures SDR avec caméra et exposition fixes.
param(
    [Parameter(Mandatory)][string]$First,
    [Parameter(Mandatory)][string]$Second,
    [Parameter(Mandatory)][int]$X,
    [Parameter(Mandatory)][int]$Y,
    [Parameter(Mandatory)][int]$Width,
    [Parameter(Mandatory)][int]$Height
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$imageA = [Drawing.Bitmap]::new((Resolve-Path -LiteralPath $First).Path)
try {
    $imageB = [Drawing.Bitmap]::new((Resolve-Path -LiteralPath $Second).Path)
    try {
        if ($imageA.Width -ne $imageB.Width -or $imageA.Height -ne $imageB.Height) {
            throw 'Les dimensions des captures divergent.'
        }
        if ($X -lt 0 -or $Y -lt 0 -or $Width -lt 1 -or $Height -lt 1 -or
            $X + $Width -gt $imageA.Width -or $Y + $Height -gt $imageA.Height) {
            throw 'La zone doit être entièrement comprise dans les deux images.'
        }
        [double]$signed = 0
        [double]$absolute = 0
        [double]$squares = 0
        [long]$count = $Width * $Height
        for ($row = $Y; $row -lt $Y + $Height; $row++) {
            for ($col = $X; $col -lt $X + $Width; $col++) {
                $a = $imageA.GetPixel($col, $row)
                $b = $imageB.GetPixel($col, $row)
                # Luma Rec.709 sur valeurs sRGB codées en 8 bits, exprimée en niveaux 0-255.
                $delta = 0.2126 * ($b.R - $a.R) + 0.7152 * ($b.G - $a.G) + 0.0722 * ($b.B - $a.B)
                $signed += $delta
                $absolute += [Math]::Abs($delta)
                $squares += $delta * $delta
            }
        }
        $mean = $signed / $count
        [ordered]@{
            first = $First
            second = $Second
            image_size = @($imageA.Width, $imageA.Height)
            roi_xywh = @($X, $Y, $Width, $Height)
            pixels = $count
            mean_delta_y8 = $mean
            mean_absolute_delta_y8 = $absolute / $count
            rms_delta_y8 = [Math]::Sqrt($squares / $count)
            stddev_delta_y8 = [Math]::Sqrt([Math]::Max(0.0, $squares / $count - $mean * $mean))
        } | ConvertTo-Json
    } finally { $imageB.Dispose() }
} finally { $imageA.Dispose() }
