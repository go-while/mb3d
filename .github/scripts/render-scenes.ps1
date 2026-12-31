param(
  [string]$Exe,
  [string[]]$Skip = @(),      # scenes this build cannot render
  [string[]]$Compact8 = @(),  # scenes rendered with --compact8 (Win64 only)
  [string[]]$Slow = @()       # scenes that get a 600 s limit instead of 120 s
)
Add-Type -AssemblyName System.Drawing
New-Item -ItemType Directory -Force renders | Out-Null
$failed = 0
$scenes = Get-ChildItem M3Parameter -Filter *.m3p | Where-Object { $Skip -notcontains $_.Name } | Sort-Object Name
if ($scenes.Count -eq 0) { throw 'no scenes found' }
foreach ($s in $scenes) {
  $png = Join-Path $PWD "renders\$($s.BaseName).png"
  $start = Get-Date
  Remove-Item mb3d_startup.log -ErrorAction SilentlyContinue
  $extra = @(); if ($Compact8 -contains $s.Name) { $extra = @('--compact8') }
  $limit = if ($Slow -contains $s.Name) { 600000 } else { 120000 }
  $p = Start-Process ".\$Exe" -PassThru -ArgumentList (@('--render', "`"$($s.FullName)`"", '--output', "`"$png`"", '--width', '200', '--height', '150', '--threads', '1') + $extra)
  $null = $p.Handle  # keeps ExitCode readable after the process ends
  if (-not $p.WaitForExit($limit)) {
    $p.Kill(); $p.WaitForExit()
    $result = 'timeout'
  } elseif ($p.ExitCode -ne 0) {
    $result = "exit $($p.ExitCode)"
  } elseif (-not (Test-Path -LiteralPath $png)) {
    $result = 'no image'
  } else {
    $result = 'blank image'
    try {
      $bmp = [System.Drawing.Bitmap]::new($png)
      $first = $bmp.GetPixel(0, 0).ToArgb()
      for ($y = 0; $y -lt $bmp.Height -and $result -ne 'ok'; $y++) {
        for ($x = 0; $x -lt $bmp.Width; $x++) {
          if ($bmp.GetPixel($x, $y).ToArgb() -ne $first) { $result = 'ok'; break }
        }
      }
      $bmp.Dispose()
    } catch { $result = 'unreadable image' }
  }
  if ($result -ne 'ok') {
    $failed++
    # the next scene rewrites this log
    if (Test-Path mb3d_startup.log) { Copy-Item mb3d_startup.log "renders\$($s.BaseName).log" }
  }
  $row = [pscustomobject]@{ scene = $s.Name; result = $result; seconds = [math]::Round(((Get-Date) - $start).TotalSeconds, 1) }
  $row | Export-Csv renders\summary.csv -Append -NoTypeInformation
  Write-Host "$($row.result)`t$($row.seconds)s`t$($row.scene)"
}
$line = "$($scenes.Count - $failed) of $($scenes.Count) scenes passed"
Write-Host $line
$line >> $env:GITHUB_STEP_SUMMARY
Import-Csv renders\summary.csv | Where-Object result -ne 'ok' |
  ForEach-Object { "- $($_.result): $($_.scene)" >> $env:GITHUB_STEP_SUMMARY }
if ($failed -gt 0) { exit 1 }

