$ErrorActionPreference = 'Stop'
if ($env:RUNNER_ENVIRONMENT -ne 'github-hosted' -or $env:GITHUB_ACTIONS -ne 'true' -or
    $env:GITHUB_REPOSITORY -ne 'Martinlee-123/StartupTray' -or $env:RUNNER_OS -ne 'Windows') {
    throw 'Signing exercise requires a disposable Windows runner'
}
$tmp = Join-Path $env:RUNNER_TEMP ("startuptray-" + [guid]::NewGuid())
New-Item -ItemType Directory -Path $tmp | Out-Null
$sdk = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Windows Kits\10\bin'
$sign = Get-ChildItem -Path "$sdk\10.*\x64\signtool.exe" -File | Sort-Object FullName -Descending | Select-Object -First 1
if (!$sign) { throw 'No Windows SDK signing utility found' }
$base = 'downloads/StartupTray-v0.9.13-RC2'
Expand-Archive -LiteralPath "$base-Portable-x64.zip" -DestinationPath "$tmp\portable"
$exe = "$tmp\portable\StartupTray.exe"
$msi = "$tmp\Setup.msi"
Copy-Item -LiteralPath "$base-Setup-x64.msi" -Destination $msi
$src = (Resolve-Path StartupTray-src).Path
g++.exe '-std=c++17' -Os -municode -static -I $src packaging/verify_trust.cpp -lcrypt32 -lbcrypt -lgdiplus -lgdi32 -luser32 -ldwmapi -lshell32 -lshlwapi -lole32 -luuid -lcomctl32 -ladvapi32 -lversion -lshcore -o "$tmp\trust.exe"
if ($LASTEXITCODE) { throw 'Trust test compile failed' }
$cert = New-SelfSignedCertificate -Subject 'CN=StartupTray temporary negative test' -Type CodeSigningCert -CertStoreLocation Cert:\CurrentUser\My -KeyExportPolicy NonExportable -NotAfter (Get-Date).AddDays(1)
try {
    foreach ($file in @($exe, $msi)) {
        if ((Get-AuthenticodeSignature -LiteralPath $file).Status -ne 'NotSigned') { throw 'Expected unsigned RC 2' }
        & $sign.FullName sign /sha1 $cert.Thumbprint /fd SHA256 $file
        if ($LASTEXITCODE) { throw 'Test signing failed' }
        $result = Get-AuthenticodeSignature -LiteralPath $file
        if ($result.Status -eq 'Valid' -or $result.SignerCertificate.Thumbprint -ne $cert.Thumbprint) {
            throw 'Expected the temporary signer and a failed trust result'
        }
        Write-Output "PASS temporary signature embedded and rejected on $([IO.Path]::GetExtension($file))"
    }
    & "$tmp\trust.exe" $msi (Resolve-Path 'downloads/StartupTray-v0.9.12-RC1-Setup-x64.msi').Path $exe
    if ($LASTEXITCODE) { throw "Native trust test failed with $LASTEXITCODE" }
} finally {
    Remove-Item -LiteralPath $cert.PSPath -DeleteKey
}
git diff --exit-code -- downloads
if ($LASTEXITCODE) { throw 'Release artifacts changed' }
