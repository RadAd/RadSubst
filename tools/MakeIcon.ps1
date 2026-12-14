# Draws the RadSubst app icon at each standard Windows size and writes it as a .ico.
# The design: a folder above a drive, joined by an arrow (a folder mapped to a drive letter), on a dark
# rounded square.
# Usage: powershell -File tools/MakeIcon.ps1 -OutIco RadSubst/RadSubst.ico [-PreviewDir <folder for PNG previews>]
param([Parameter(Mandatory)][string]$OutIco, [string]$PreviewDir)
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing @'
using System; using System.Drawing; using System.Drawing.Drawing2D;
public static class IconArt {
    static GraphicsPath Round(RectangleF r, float rad) {
        var p = new GraphicsPath(); float d = rad * 2;
        p.AddArc(r.X, r.Y, d, d, 180, 90); p.AddArc(r.Right - d, r.Y, d, d, 270, 90);
        p.AddArc(r.Right - d, r.Bottom - d, d, d, 0, 90); p.AddArc(r.X, r.Bottom - d, d, d, 90, 90);
        p.CloseFigure(); return p;
    }
    // Draws on a 256-unit canvas scaled to size.
    public static Bitmap Draw(int size) {
        var bmp = new Bitmap(size, size, System.Drawing.Imaging.PixelFormat.Format32bppArgb);
        float unitsPerPixel = 256f / size;
        bool small = size <= 24;
        var accent = Color.FromArgb(255, 0x3A, 0xA0, 0xF0);
        var folderColor = Color.FromArgb(255, 0xF2, 0xC0, 0x4E);
        using (var g = Graphics.FromImage(bmp)) {
            g.SmoothingMode = SmoothingMode.AntiAlias; g.PixelOffsetMode = PixelOffsetMode.HighQuality;
            g.ScaleTransform(size / 256f, size / 256f);

            // The square, shading slightly darker towards the bottom, with a faint lighter edge so it
            // stands out on a dark taskbar. Small sizes fill more of the canvas.
            float pad = small ? unitsPerPixel * 0.5f : 8;
            var square = new RectangleF(pad, pad, 256 - 2 * pad, 256 - 2 * pad);
            using (var path = Round(square, square.Width * 0.15f)) {
                using (var b = new LinearGradientBrush(square, Color.FromArgb(255, 0x24, 0x27, 0x2B), Color.FromArgb(255, 0x19, 0x1A, 0x1C), LinearGradientMode.Vertical))
                    g.FillPath(b, path);
                using (var pen = new Pen(Color.FromArgb(255, 0x34, 0x37, 0x3C), Math.Max(3f, unitsPerPixel)))
                    g.DrawPath(pen, path);
            }

            // The folder: a tab and a body, top of the square. Small sizes drop the arrow and make both shapes bigger.
            float fx = small ? 50 : 62, fw = 256 - 2 * fx, fy = small ? 34 : 44, fh = small ? 82 : 70, tab = small ? 18 : 16;
            using (var b = new SolidBrush(folderColor)) {
                using (var p = Round(new RectangleF(fx, fy, fw * 0.45f, tab * 2), tab * 0.6f)) g.FillPath(b, p);
                using (var p = Round(new RectangleF(fx, fy + tab, fw, fh - tab), 12)) g.FillPath(b, p);
            }

            // The arrow from the folder down to the drive.
            if (!small) {
                float ax = 128, top = fy + fh + 10, bottom = 150, head = 16;
                using (var pen = new Pen(Color.FromArgb(255, 0xE6, 0xE8, 0xEB), 12) { StartCap = LineCap.Round, EndCap = LineCap.Round, LineJoin = LineJoin.Round }) {
                    g.DrawLine(pen, ax, top, ax, bottom);
                    g.DrawLines(pen, new[] { new PointF(ax - head, bottom - head), new PointF(ax, bottom), new PointF(ax + head, bottom - head) });
                }
            }

            // The drive: a wide rounded box with a light along its front.
            float dx = small ? 34 : 40, dw = 256 - 2 * dx, dy = small ? 140 : 164, dh = small ? 82 : 58;
            var drive = new RectangleF(dx, dy, dw, dh);
            using (var p = Round(drive, small ? 16 : 14)) {
                using (var b = new LinearGradientBrush(drive, accent, Color.FromArgb(255, 0x1F, 0x78, 0xC8), LinearGradientMode.Vertical))
                    g.FillPath(b, p);
            }
            float led = small ? 26 : 16;
            using (var b = new SolidBrush(Color.FromArgb(255, 0x7C, 0xF0, 0x9A)))
                g.FillEllipse(b, drive.Right - led * 2.2f, drive.Y + (dh - led) / 2, led, led);
            if (!small) {
                using (var pen = new Pen(Color.FromArgb(160, 0x10, 0x30, 0x55), 8) { StartCap = LineCap.Round, EndCap = LineCap.Round })
                    g.DrawLine(pen, drive.X + 24, drive.Y + dh / 2, drive.X + dw * 0.55f, drive.Y + dh / 2);
            }
        }
        return bmp;
    }
}
'@
$sizes = 16, 20, 24, 32, 40, 48, 64, 256
$pngs = foreach ($size in $sizes) {
    $bmp = [IconArt]::Draw($size); $ms = New-Object IO.MemoryStream; $bmp.Save($ms, [Drawing.Imaging.ImageFormat]::Png)
    if ($PreviewDir) { $bmp.Save((Join-Path $PreviewDir "icon_$size.png"), [Drawing.Imaging.ImageFormat]::Png) }
    ,$ms.ToArray()
}
# ICO: header, one directory entry per image, then the PNG data.
$out = New-Object IO.MemoryStream; $w = New-Object IO.BinaryWriter $out
$w.Write([UInt16]0); $w.Write([UInt16]1); $w.Write([UInt16]$sizes.Count)
$offset = 6 + 16 * $sizes.Count
for ($i = 0; $i -lt $sizes.Count; $i++) {
    $s = $sizes[$i]; $len = $pngs[$i].Length
    $w.Write([byte]($s % 256)); $w.Write([byte]($s % 256)); $w.Write([byte]0); $w.Write([byte]0)
    $w.Write([UInt16]1); $w.Write([UInt16]32); $w.Write([UInt32]$len); $w.Write([UInt32]$offset); $offset += $len
}
foreach ($p in $pngs) { $w.Write([byte[]]$p) }
[IO.File]::WriteAllBytes($OutIco, $out.ToArray())
"wrote $OutIco ($($out.Length) bytes)"
