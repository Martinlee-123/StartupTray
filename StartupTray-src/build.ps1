param([switch]$Test, [string]$OutDir = (Join-Path $PSScriptRoot 'out'))
$ErrorActionPreference = 'Stop'
$compiler = (Get-Command 'g++.exe').Source
$resourceCompiler = Join-Path (Split-Path $compiler) 'windres.exe'
$out = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutDir)
[IO.Directory]::CreateDirectory($out) | Out-Null
Push-Location $PSScriptRoot
try {
  $res = Join-Path $out 'startup.res.o'
  & $resourceCompiler -i startup.rc -O coff -o $res
  if ($LASTEXITCODE) { throw 'Could not compile resources.' }
  $options = @('-std=c++17','-Os','-finput-charset=UTF-8','-Wall','-Wextra','-Wno-missing-field-initializers','-municode','-static','-fstack-protector-strong','-ffunction-sections','-fdata-sections','-Wl,--no-insert-timestamp,--gc-sections,--dynamicbase,--nxcompat,--high-entropy-va','-s')
  $libs = @('-lcrypt32','-lbcrypt','-lgdiplus','-lgdi32','-luser32','-ldwmapi','-lshell32','-lshlwapi','-lole32','-luuid','-lcomctl32','-ladvapi32','-lversion','-lshcore')
  if ($Test) {
    $bin = Join-Path $out 'StartupTray-tests.exe'
    & $compiler @options '-DSTARTUPTRAY_TEST' 'main.cpp' $res @libs -o $bin
    if ($LASTEXITCODE) { throw 'Test build failed.' }
    Push-Location $out
    try {
      & $bin
      if ($LASTEXITCODE) { throw 'Tests failed.' }
    } finally { Pop-Location }
  } else {
    $bin = Join-Path $out 'StartupTray.exe'
    & $compiler @options '-mwindows' 'main.cpp' $res @libs -o $bin
    if ($LASTEXITCODE) { throw 'Build failed.' }
    Get-Item -LiteralPath $bin | Select-Object FullName, Length
  }
} finally { Pop-Location }
