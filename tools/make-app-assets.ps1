[CmdletBinding()]
param()

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

Add-Type -AssemblyName System.Drawing

# Renders the application icon and the package logos from the Halo mark's geometry:
# the same 64-unit drawing the app's HaloMark control and the reference client's
# HaloMark.tsx use. Two rounded bars form an H, and a ring tilted -16 degrees about
# (32, 34) passes behind the bars at the top and in front of them at the bottom, with
# the bars cut clear of the front half.
#
# Halo Ember's logo is the bare mark everywhere: the README, the app, and the icons
# Windows shows (the executable, shortcuts, the taskbar, Start and notifications),
# where it reads on light and dark taskbars alike. Without -NoTile an asset is
# drawn on a dark, warm rounded tile instead, a radial glow from #3A1A14 (above
# the centre) to #140B0A. The bars run from amber
# #FFB347 at the top through #FF6A3D to red #E5484D at the base, like a coal; the
# ring is a deep ember red, #A31D1D. The mark fills 80% of the tile.
#
# GDI+ fills regions without antialiasing, so every asset is drawn at eight times its
# size and scaled down with a prefiltering bicubic resample.

$assetsDirectory = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\src\HaloDesktop\Assets'))

$barColors = @(
    [System.Drawing.Color]::FromArgb(255, 0xFF, 0xB3, 0x47),
    [System.Drawing.Color]::FromArgb(255, 0xFF, 0x6A, 0x3D),
    [System.Drawing.Color]::FromArgb(255, 0xE5, 0x48, 0x4D))
$ringColor = [System.Drawing.Color]::FromArgb(255, 0xA3, 0x1D, 0x1D)
$tileGlow = [System.Drawing.Color]::FromArgb(255, 0x3A, 0x1A, 0x14)
$tileEdge = [System.Drawing.Color]::FromArgb(255, 0x14, 0x0B, 0x0A)
# The mark's share of the tile, and the tile's corner radius as a share of its side.
$markInTile = 0.80
$tileRadius = 0.223
$supersample = 8
# The mark fills 98% of its square, so the ring's round caps never touch the edge.
$markFill = 0.98

# At or below 24 pixels the ring is drawn heavier and stands closer to the bars, or
# it thins past a pixel and its clearance cuts the H into four pieces.
function Get-MarkWeight([double] $markPixels) {
    if ($markPixels -le 24) {
        return @{ RingWidth = 7.0; Clearance = 3.0 }
    }
    return @{ RingWidth = 5.0; Clearance = 5.0 }
}

function New-RingHalf([bool] $front) {
    # SVG "M5 34 A27 9.5 0 0 1 59 34" (back) and "... 0 0 0 59 34" (front): the
    # ellipse centred on (32, 34), from its left end over the top or under the bottom.
    $path = [System.Drawing.Drawing2D.GraphicsPath]::new()
    $sweep = if ($front) { -180.0 } else { 180.0 }
    $path.AddArc([System.Drawing.RectangleF]::new(5.0, 24.5, 54.0, 19.0), 180.0, $sweep)
    $tilt = [System.Drawing.Drawing2D.Matrix]::new()
    $tilt.RotateAt(-16.0, [System.Drawing.PointF]::new(32.0, 34.0))
    $path.Transform($tilt)
    $tilt.Dispose()
    return $path
}

function New-Bars {
    $path = [System.Drawing.Drawing2D.GraphicsPath]::new()
    foreach ($left in 13.0, 39.0) {
        # 12 wide, 50 tall, rx 6: fully rounded ends.
        $path.StartFigure()
        $path.AddArc([System.Drawing.RectangleF]::new($left, 7.0, 12.0, 12.0), 180.0, 180.0)
        $path.AddArc([System.Drawing.RectangleF]::new($left, 45.0, 12.0, 12.0), 0.0, 180.0)
        $path.CloseFigure()
    }
    return $path
}

# Draws the mark into a square of $markPixels at ($left, $top) on $graphics, whose
# pixels are $scale times the final asset's.
function Draw-Mark($graphics, [double] $left, [double] $top, [double] $markPixels, [double] $scale) {
    $weight = Get-MarkWeight $markPixels
    $unit = $markPixels * $markFill * $scale / 64.0
    $inset = $markPixels * (1.0 - $markFill) / 2.0 * $scale
    $state = $graphics.Save()
    $graphics.TranslateTransform([single]($left * $scale + $inset), [single]($top * $scale + $inset))
    $graphics.ScaleTransform([single]$unit, [single]$unit)

    $back = New-RingHalf $false
    $front = New-RingHalf $true
    $bars = New-Bars
    $ringPen = [System.Drawing.Pen]::new($ringColor, [single]$weight.RingWidth)
    $ringPen.StartCap = [System.Drawing.Drawing2D.LineCap]::Round
    $ringPen.EndCap = [System.Drawing.Drawing2D.LineCap]::Round
    $bandPen = [System.Drawing.Pen]::new([System.Drawing.Color]::Black, [single]($weight.RingWidth + $weight.Clearance))
    $bandPen.StartCap = [System.Drawing.Drawing2D.LineCap]::Round
    $bandPen.EndCap = [System.Drawing.Drawing2D.LineCap]::Round
    $band = $front.Clone()
    # Top to bottom over the bars' height (y 7 to 57 in mark units).
    $barBrush = [System.Drawing.Drawing2D.LinearGradientBrush]::new(
        [System.Drawing.PointF]::new(0.0, 7.0), [System.Drawing.PointF]::new(0.0, 57.0),
        $barColors[0], $barColors[2])
    $blend = [System.Drawing.Drawing2D.ColorBlend]::new(3)
    $blend.Colors = $barColors
    $blend.Positions = [single[]]@(0.0, 0.5, 1.0)
    $barBrush.InterpolationColors = $blend
    $barBrush.WrapMode = [System.Drawing.Drawing2D.WrapMode]::TileFlipXY
    $region = $null
    try {
        $graphics.DrawPath($ringPen, $back)
        $band.Widen($bandPen)
        $region = [System.Drawing.Region]::new($bars)
        $region.Exclude($band)
        $graphics.FillRegion($barBrush, $region)
        $graphics.DrawPath($ringPen, $front)
    }
    finally {
        if ($region) { $region.Dispose() }
        $barBrush.Dispose()
        $band.Dispose()
        $bandPen.Dispose()
        $ringPen.Dispose()
        $bars.Dispose()
        $front.Dispose()
        $back.Dispose()
        $graphics.Restore($state)
    }
}

# The tile: a rounded square of $tilePixels at ($left, $top), in canvas pixels.
function Draw-Tile($graphics, [double] $left, [double] $top, [double] $tilePixels) {
    $radius = $tilePixels * $tileRadius
    $diameter = $radius * 2.0
    $shape = [System.Drawing.Drawing2D.GraphicsPath]::new()
    $shape.AddArc([System.Drawing.RectangleF]::new($left, $top, $diameter, $diameter), 180.0, 90.0)
    $shape.AddArc([System.Drawing.RectangleF]::new($left + $tilePixels - $diameter, $top, $diameter, $diameter), 270.0, 90.0)
    $shape.AddArc([System.Drawing.RectangleF]::new($left + $tilePixels - $diameter, $top + $tilePixels - $diameter, $diameter, $diameter), 0.0, 90.0)
    $shape.AddArc([System.Drawing.RectangleF]::new($left, $top + $tilePixels - $diameter, $diameter, $diameter), 90.0, 90.0)
    $shape.CloseFigure()
    # The glow: centred above the middle, fading to the edge colour over 0.8 of
    # the side. The edge colour is laid first, so the corners the glow's circle
    # misses are not left empty.
    $glowRadius = $tilePixels * 0.8
    $glowShape = [System.Drawing.Drawing2D.GraphicsPath]::new()
    $glowShape.AddEllipse([System.Drawing.RectangleF]::new(
        $left + $tilePixels * 0.5 - $glowRadius, $top + $tilePixels * 0.35 - $glowRadius,
        $glowRadius * 2.0, $glowRadius * 2.0))
    $edgeBrush = [System.Drawing.SolidBrush]::new($tileEdge)
    $glowBrush = [System.Drawing.Drawing2D.PathGradientBrush]::new($glowShape)
    $state = $graphics.Save()
    try {
        $glowBrush.CenterColor = $tileGlow
        $glowBrush.SurroundColors = [System.Drawing.Color[]]@($tileEdge)
        $graphics.FillPath($edgeBrush, $shape)
        $graphics.SetClip($shape)
        $graphics.FillPath($glowBrush, $glowShape)
    }
    finally {
        $graphics.Restore($state)
        $glowBrush.Dispose()
        $edgeBrush.Dispose()
        $glowShape.Dispose()
        $shape.Dispose()
    }
}

# A transparent canvas of $Width x $Height with the logo centred at $TileSize:
# the tile with the mark inside it, or with -NoTile the mark alone at that size.
function New-MarkBitmap([int] $Width, [int] $Height, [int] $TileSize, [switch] $NoTile) {
    if ($TileSize -gt $Width -or $TileSize -gt $Height) {
        throw "A $TileSize px logo does not fit a $Width x $Height asset."
    }
    $MarkSize = if ($NoTile) { $TileSize } else { $TileSize * $markInTile }

    $large = [System.Drawing.Bitmap]::new(
        $Width * $supersample,
        $Height * $supersample,
        [System.Drawing.Imaging.PixelFormat]::Format32bppPArgb)
    $graphics = [System.Drawing.Graphics]::FromImage($large)
    try {
        $graphics.Clear([System.Drawing.Color]::Transparent)
        $graphics.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
        $graphics.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
        $tileLeft = ($Width - $TileSize) / 2.0
        $tileTop = ($Height - $TileSize) / 2.0
        if (-not $NoTile) {
            Draw-Tile $graphics ($tileLeft * $supersample) ($tileTop * $supersample) ($TileSize * $supersample)
        }
        $left = ($Width - $MarkSize) / 2.0
        $top = ($Height - $MarkSize) / 2.0
        Draw-Mark $graphics $left $top $MarkSize $supersample
    }
    finally {
        $graphics.Dispose()
    }

    $bitmap = [System.Drawing.Bitmap]::new($Width, $Height, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    try {
        $graphics.Clear([System.Drawing.Color]::Transparent)
        $graphics.CompositingMode = [System.Drawing.Drawing2D.CompositingMode]::SourceCopy
        $graphics.CompositingQuality = [System.Drawing.Drawing2D.CompositingQuality]::HighQuality
        $graphics.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
        $graphics.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
        $attributes = [System.Drawing.Imaging.ImageAttributes]::new()
        try {
            # Clamp rather than wrap at the edges, so no colour bleeds in from the
            # opposite side of the canvas.
            $attributes.SetWrapMode([System.Drawing.Drawing2D.WrapMode]::TileFlipXY)
            $graphics.DrawImage(
                $large,
                [System.Drawing.Rectangle]::new(0, 0, $Width, $Height),
                0, 0, $large.Width, $large.Height,
                [System.Drawing.GraphicsUnit]::Pixel,
                $attributes)
        }
        finally {
            $attributes.Dispose()
        }
    }
    finally {
        $graphics.Dispose()
        $large.Dispose()
    }
    return $bitmap
}

function New-HaloAsset {
    param(
        [Parameter(Mandatory)]
        [string] $Name,

        [Parameter(Mandatory)]
        [int] $Width,

        [Parameter(Mandatory)]
        [int] $Height,

        [Parameter(Mandatory)]
        [int] $TileSize,

        [switch] $NoTile
    )

    $bitmap = New-MarkBitmap $Width $Height $TileSize -NoTile:$NoTile
    try {
        $bitmap.Save((Join-Path $assetsDirectory $Name), [System.Drawing.Imaging.ImageFormat]::Png)
    }
    finally {
        $bitmap.Dispose()
    }
}

function New-HaloIcon {
    param(
        [Parameter(Mandatory)]
        [string] $Name,

        [Parameter(Mandatory)]
        [int[]] $Sizes
    )

    # Each frame is drawn at its own size rather than scaled from one master, so the
    # small frames get the heavier ring.
    $sorted = @($Sizes | Sort-Object)
    $frames = [System.Collections.Generic.List[byte[]]]::new()
    foreach ($size in $sorted) {
        $bitmap = New-MarkBitmap $size $size $size -NoTile
        $stream = [System.IO.MemoryStream]::new()
        try {
            $bitmap.Save($stream, [System.Drawing.Imaging.ImageFormat]::Png)
            $frames.Add($stream.ToArray())
        }
        finally {
            $stream.Dispose()
            $bitmap.Dispose()
        }
    }

    # ICO container: a 6-byte ICONDIR, then one 16-byte ICONDIRENTRY per frame,
    # then the frame payloads. The frames are PNG rather than BMP, which Windows
    # has accepted at every size since Vista and which keeps the file small.
    $writer = [System.IO.BinaryWriter]::new([System.IO.File]::Create((Join-Path $assetsDirectory $Name)))
    try {
        $writer.Write([uint16]0)
        $writer.Write([uint16]1)
        $writer.Write([uint16]$frames.Count)

        $offset = 6 + (16 * $frames.Count)
        for ($index = 0; $index -lt $frames.Count; $index++) {
            $size = $sorted[$index]
            # 256 is stored as 0 because the field is a single byte.
            $writer.Write([byte]($size % 256))
            $writer.Write([byte]($size % 256))
            $writer.Write([byte]0)
            $writer.Write([byte]0)
            $writer.Write([uint16]1)
            $writer.Write([uint16]32)
            $writer.Write([uint32]$frames[$index].Length)
            $writer.Write([uint32]$offset)
            $offset += $frames[$index].Length
        }

        foreach ($frame in $frames) {
            $writer.Write($frame)
        }
    }
    finally {
        $writer.Dispose()
    }
}

# The logo on its own, for the README.
New-HaloAsset -Name 'halo-mark.png' -Width 512 -Height 512 -TileSize 512 -NoTile

New-HaloAsset -Name 'LockScreenLogo.scale-200.png' -Width 48 -Height 48 -TileSize 38 -NoTile
New-HaloAsset -Name 'StoreLogo.png' -Width 50 -Height 50 -TileSize 40 -NoTile
New-HaloAsset -Name 'Square44x44Logo.targetsize-24_altform-unplated.png' -Width 24 -Height 24 -TileSize 20 -NoTile
New-HaloAsset -Name 'Square44x44Logo.scale-200.png' -Width 88 -Height 88 -TileSize 68 -NoTile
New-HaloAsset -Name 'Square150x150Logo.scale-200.png' -Width 300 -Height 300 -TileSize 220 -NoTile
New-HaloAsset -Name 'Wide310x150Logo.scale-200.png' -Width 620 -Height 300 -TileSize 220 -NoTile
New-HaloAsset -Name 'SplashScreen.scale-200.png' -Width 1240 -Height 600 -TileSize 240 -NoTile

# Used for the executable's own icon, the installer, and the shortcuts it
# creates. Explorer, the taskbar, and the Alt+Tab list each pick a different
# size out of this one file, so all of them are present.
# Besides the usual sizes, a frame for the taskbar at each display scale (24 logical
# pixels: 30, 36, 42 at 125, 150, 175%) and the larger shell views (60, 72), which
# WindowSizing loads by exact size so Windows never scales one and blurs it.
New-HaloIcon -Name 'Halo.ico' -Sizes @(16, 20, 24, 30, 32, 36, 40, 42, 48, 60, 64, 72, 128, 256)
