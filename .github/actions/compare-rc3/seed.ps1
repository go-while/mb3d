# Instrument the runner checkout only. Keep the source encoding and line endings.
$path = Join-Path $PWD 'Mand.pas'
$source = [IO.File]::ReadAllText($path, [Text.Encoding]::Latin1)
$call = [regex]'(?m)^    Randomize;(?=\r?$)'
if ($call.Matches($source).Count -ne 1) { throw "Expected one startup Randomize in $path" }
[IO.File]::WriteAllText($path, $call.Replace($source, '    RandSeed := 12345;'), [Text.Encoding]::Latin1)
Write-Host "Set startup RandSeed to 12345 in $path"
