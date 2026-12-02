
param([string]$Out)
$templates=[IO.File]::ReadAllText((Join-Path $PSScriptRoot 'BuildSodaLabels.ps1'))
$helper=$templates.Substring($templates.IndexOf('Add-Type'),$templates.IndexOf('New-Item -ItemType Directory')-$templates.IndexOf('Add-Type'))
. ([ScriptBlock]::Create($helper))
function Wave($g,$hex,$base,$rise,$offset) {
 $path=[Drawing.Drawing2D.GraphicsPath]::new()
 $path.AddBezier(0,$base,640,($base+$rise),1340,($base-$rise),2048,($base+$offset))
 $path.AddLine(2048,($base+$offset),2048,1024); $path.AddLine(2048,1024,0,1024); $path.CloseFigure()
 $br=B $hex;$g.FillPath($br,$path);$br.Dispose();$path.Dispose()
}
function RangeContour($g,$seed,$base,$ink) {
 $rnd=[Random]::new($seed)
 $points=[Collections.Generic.List[Drawing.PointF]]::new()
 for($x=0;$x -le 2048;$x+=32){
  $y=$base+45*[Math]::Sin($x/104.)+31*[Math]::Sin($x/59.)+$rnd.Next(-10,11)
  $points.Add([Drawing.PointF]::new($x,$y))
 }
 $points.Add([Drawing.PointF]::new(2048,1024));$points.Add([Drawing.PointF]::new(0,1024))
 $br=B $ink;$g.FillPolygon($br,$points.ToArray());$br.Dispose()
}
function Peach($g,$x,$y,$w,$h,$a,$b){
 $path=[Drawing.Drawing2D.GraphicsPath]::new();$path.AddEllipse($x,$y,$w,$h)
 $gradient=[Drawing.Drawing2D.PathGradientBrush]::new($path)
 $gradient.CenterPoint=[Drawing.PointF]::new(($x+$w*.34),($y+$h*.27))
 $gradient.CenterColor=C $a
 $gradient.SurroundColors=[Drawing.Color[]]@((C $b))
 $g.FillPath($gradient,$path);$gradient.Dispose();$path.Dispose()
}
New-Item -ItemType Directory -Force $Out | Out-Null
$spec=@(
 @{Key='EauSource';Title='EAU';Subtitle='DE SOURCE';Slogan='LIMPIDITÉ AU NATUREL';Top='#114F95';Bottom='#FAFCFF';Ink='#143C66';Accent='#49A0DC';Veil='#E7F5FF';Bar='#18548C';Code='SRC-050';Details=@('Eau de source.','Origine fictive : France.','À conserver à l''abri de la chaleur et du soleil.','Bouteille et bouchon : bac de tri.','Hydratation : jauge pleine.')},
 @{Key='ThePeche';Title='THÉ GLACÉ';Subtitle='PÊCHE';Slogan='INFUSION DE THÉ NOIR';Top='#F6CF65';Bottom='#FDE5A0';Ink='#482718';Accent='#A63E26';Veil='#FFF0BD';Bar='#793623';Code='THP-050';Details=@('Eau, infusion de thé noir,','sucre, arôme de pêche.','Pour 100 ml : 122 kJ / 29 kcal.','Glucides : 7,1 g, dont sucres 7,1 g.','Infusé à froid, pas à l''AFK.')},
 @{Key='EauMinerale';Title='EAU';Subtitle='MINÉRALE';Slogan='NATURELLE';Top='#143D32';Bottom='#235545';Ink='#FFFAEB';Accent='#AEC1AB';Veil='#204B3D';Bar='#0C3028';Code='MIN-050';Details=@('Eau minérale naturelle.','À conserver à l''abri du soleil.','Bouteille et bouchon : bac de tri.','Composition fictive pour Market Empire.','Point de sauvegarde : source.')}
)
foreach($a in $spec){
 $bm=[Drawing.Bitmap]::new(2048,1024,[Drawing.Imaging.PixelFormat]::Format24bppRgb)
 $g=[Drawing.Graphics]::FromImage($bm);$g.SmoothingMode=[Drawing.Drawing2D.SmoothingMode]::AntiAlias
 $g.TextRenderingHint=[Drawing.Text.TextRenderingHint]::AntiAliasGridFit
 $grad=[Drawing.Drawing2D.LinearGradientBrush]::new([Drawing.Rectangle]::new(0,0,2048,1024),(C $a.Top),(C $a.Bottom),[Drawing.Drawing2D.LinearGradientMode]::Vertical)
 $g.FillRectangle($grad,0,0,2048,1024);$grad.Dispose()
 if($a.Key -eq 'EauSource'){
  Wave $g '#F7FCFF' 230 240 -36
  Wave $g '#D3EDFF' 702 195 -140
  Wave $g '#59AFE6' 773 195 -130
  Wave $g '#2477B3' 817 221 85
 }elseif($a.Key -eq 'EauMinerale'){
  RangeContour $g 609 656 '#587967'; RangeContour $g 771 716 '#799383'; RangeContour $g 995 784 '#B2B9A6'; RangeContour $g 881 856 '#EFEDDA'
 }else{
  Wave $g '#FFB892' 740 85 -70;Wave $g '#ED9A74' 823 -35 -150
  Leaf $g 420 647 150 45 -33 '#4E703B';Leaf $g 632 639 149 44 -24 '#627845'
  Peach $g 420 620 195 179 '#FDC674' '#BA4C2F'
  Peach $g 561 672 143 122 '#FFF09C' '#D97850'
  Ell $g '#9F442C' 607 698 46 65
  Ell $g '#DA8050' 616 705 22 47
 }
 $cream='#FFFAEE'
 $brand=if($a.Key -eq 'ThePeche'){$a.Ink}else{$cream}
 Ink $g 'MARKET EMPIRE' $brand 46 512 88 $true $true
 Fill $g $a.Accent 342 168 340 3
 Ell $g $a.Accent 507 164 10 10
 $big=if($a.Key -eq 'ThePeche'){96}else{158}
 Ink $g $a.Title $a.Ink $big 512 262 $true $true $true
 Ink $g $a.Subtitle $(if($a.Key -eq 'ThePeche'){$a.Accent}else{$a.Ink}) 86 512 430 $true $true
 Ink $g $a.Slogan $a.Ink 34 512 552 $true $true
 Fill $g $a.Bar 384 877 256 77
 Ink $g '50 cl' $cream 42 512 889 $true $true
 Fill $g $a.Veil 1144 100 746 828;Fill $g $a.Accent 1144 100 6 828
 Fill $g $a.Bar 1150 106 734 83
 Ink $g ($a.Title+' '+$a.Subtitle) $cream 41 1171 122 $true
 $y=232
 foreach($line in $a.Details){Ink $g $line $a.Ink 29 1174 $y;Fill $g $a.Accent 1174 ($y+51) 680 1;$y+=75}
 Ink $g 'Volume net : 50 cl • Produit fictif' $a.Ink 27 1174 651 $true
 Fill $g '#FEFDF4' 1410 734 430 116
 $rnd=[Random]::new($a.Code[0].GetHashCode());$x=1440
 while($x -lt 1812){$bar=$rnd.Next(2,7);Fill $g '#121817' $x 749 $bar 63;$x+=$bar+$rnd.Next(2,7)}
 Ink $g ('LOT '+$a.Code+' / ME') '#121817' 19 1620 821 $true $true
 $path=Join-Path $Out ("ME_"+$a.Key+"_BaseColor.png")
 $bm.Save($path,[Drawing.Imaging.ImageFormat]::Png);$g.Dispose();$bm.Dispose()
 Write-Output $path
}
