@echo off
title GNPE agent T490 - instalator
net session >nul 2>&1
if %errorlevel% neq 0 (
  echo Prosze o uprawnienia administratora...
  powershell -Command "Start-Process '%~f0' -Verb RunAs"
  exit /b
)
set "DIR=%USERPROFILE%\gnpe-agent"
mkdir "%DIR%" 2>nul
if exist "%TEMP%\gnpe-agent.b64" del "%TEMP%\gnpe-agent.b64"
echo IyBHTlBFIGFnZW50IGZvciBUaGlua1BhZCBUNDkwIC0gc2VydmVzIHN0YXR1cyBKU09OIG9uIExBTiBwb3J0IDg3NjYKJEVycm9y>>"%TEMP%\gnpe-agent.b64"
echo QWN0aW9uUHJlZmVyZW5jZSA9ICdTaWxlbnRseUNvbnRpbnVlJwokbGlzdGVuZXIgPSBOZXctT2JqZWN0IFN5c3RlbS5OZXQuSHR0>>"%TEMP%\gnpe-agent.b64"
echo cExpc3RlbmVyCiRsaXN0ZW5lci5QcmVmaXhlcy5BZGQoJ2h0dHA6Ly8rOjg3NjYvJykKJGxpc3RlbmVyLlN0YXJ0KCkKd2hpbGUg>>"%TEMP%\gnpe-agent.b64"
echo KCRsaXN0ZW5lci5Jc0xpc3RlbmluZykgewogICRjdHggPSAkbGlzdGVuZXIuR2V0Q29udGV4dCgpCiAgdHJ5IHsKICAgICRvcyA9>>"%TEMP%\gnpe-agent.b64"
echo IEdldC1DaW1JbnN0YW5jZSBXaW4zMl9PcGVyYXRpbmdTeXN0ZW0KICAgICRjcyA9IEdldC1DaW1JbnN0YW5jZSBXaW4zMl9Db21w>>"%TEMP%\gnpe-agent.b64"
echo dXRlclN5c3RlbQogICAgJGRpc2sgPSBHZXQtQ2ltSW5zdGFuY2UgV2luMzJfTG9naWNhbERpc2sgLUZpbHRlciAiRGV2aWNlSUQ9>>"%TEMP%\gnpe-agent.b64"
echo J0M6JyIKICAgICRkaXNrMiA9IEdldC1DaW1JbnN0YW5jZSBXaW4zMl9Mb2dpY2FsRGlzayB8IFdoZXJlLU9iamVjdCB7ICRfLkRy>>"%TEMP%\gnpe-agent.b64"
echo aXZlVHlwZSAtZXEgMyAtYW5kICRfLkRldmljZUlEIC1uZSAnQzonIH0gfCBTZWxlY3QtT2JqZWN0IC1GaXJzdCAxCiAgICAkYmF0>>"%TEMP%\gnpe-agent.b64"
echo ID0gR2V0LUNpbUluc3RhbmNlIFdpbjMyX0JhdHRlcnkgfCBTZWxlY3QtT2JqZWN0IC1GaXJzdCAxCiAgICAkY3B1ID0gKEdldC1D>>"%TEMP%\gnpe-agent.b64"
echo aW1JbnN0YW5jZSBXaW4zMl9QZXJmRm9ybWF0dGVkRGF0YV9QZXJmT1NfUHJvY2Vzc29yIC1GaWx0ZXIgIk5hbWU9J19Ub3RhbCci>>"%TEMP%\gnpe-agent.b64"
echo KS5QZXJjZW50UHJvY2Vzc29yVGltZQogICAgJHVwdGltZSA9IFtpbnRdKChHZXQtRGF0ZSkgLSAkb3MuTGFzdEJvb3RVcFRpbWUp>>"%TEMP%\gnpe-agent.b64"
echo LlRvdGFsU2Vjb25kcwogICAgJGRhdGEgPSBbb3JkZXJlZF1AewogICAgICBuYW1lID0gJGVudjpDT01QVVRFUk5BTUUKICAgICAg>>"%TEMP%\gnpe-agent.b64"
echo dXB0aW1lX3MgPSAkdXB0aW1lCiAgICAgIGNwdV9wY3QgPSBbaW50XSRjcHUKICAgICAgcmFtX2ZyZWVfZ2IgPSBbbWF0aF06OlJv>>"%TEMP%\gnpe-agent.b64"
echo dW5kKCRvcy5GcmVlUGh5c2ljYWxNZW1vcnkgLyAxTUIsIDIpCiAgICAgIHJhbV90b3RhbF9nYiA9IFttYXRoXTo6Um91bmQoJGNz>>"%TEMP%\gnpe-agent.b64"
echo LlRvdGFsUGh5c2ljYWxNZW1vcnkgLyAxR0IsIDEpCiAgICAgIGRpc2tfZnJlZV9nYiA9IFttYXRoXTo6Um91bmQoJGRpc2suRnJl>>"%TEMP%\gnpe-agent.b64"
echo ZVNwYWNlIC8gMUdCLCAxKQogICAgICBkaXNrMl9sZXR0ZXIgPSBpZiAoJGRpc2syKSB7ICRkaXNrMi5EZXZpY2VJRCB9IGVsc2Ug>>"%TEMP%\gnpe-agent.b64"
echo eyAkbnVsbCB9CiAgICAgIGRpc2syX2ZyZWVfZ2IgPSBpZiAoJGRpc2syKSB7IFttYXRoXTo6Um91bmQoJGRpc2syLkZyZWVTcGFj>>"%TEMP%\gnpe-agent.b64"
echo ZSAvIDFHQiwgMSkgfSBlbHNlIHsgJG51bGwgfQogICAgICBiYXR0ZXJ5X3BjdCA9IGlmICgkYmF0KSB7IFtpbnRdJGJhdC5Fc3Rp>>"%TEMP%\gnpe-agent.b64"
echo bWF0ZWRDaGFyZ2VSZW1haW5pbmcgfSBlbHNlIHsgJG51bGwgfQogICAgICBiYXR0ZXJ5X2NoYXJnaW5nID0gaWYgKCRiYXQpIHsg>>"%TEMP%\gnpe-agent.b64"
echo W2ludF0kYmF0LkJhdHRlcnlTdGF0dXMgLWluIDIsNiw3LDgsOSB9IGVsc2UgeyAkbnVsbCB9CiAgICB9CiAgICAkanNvbiA9ICRk>>"%TEMP%\gnpe-agent.b64"
echo YXRhIHwgQ29udmVydFRvLUpzb24gLUNvbXByZXNzCiAgICAkYnl0ZXMgPSBbVGV4dC5FbmNvZGluZ106OlVURjguR2V0Qnl0ZXMo>>"%TEMP%\gnpe-agent.b64"
echo JGpzb24pCiAgICAkY3R4LlJlc3BvbnNlLkNvbnRlbnRUeXBlID0gJ2FwcGxpY2F0aW9uL2pzb24nCiAgICAkY3R4LlJlc3BvbnNl>>"%TEMP%\gnpe-agent.b64"
echo Lk91dHB1dFN0cmVhbS5Xcml0ZSgkYnl0ZXMsIDAsICRieXRlcy5MZW5ndGgpCiAgfSBjYXRjaCB7CiAgICAkY3R4LlJlc3BvbnNl>>"%TEMP%\gnpe-agent.b64"
echo LlN0YXR1c0NvZGUgPSA1MDAKICB9IGZpbmFsbHkgewogICAgJGN0eC5SZXNwb25zZS5DbG9zZSgpCiAgfQp9Cg==>>"%TEMP%\gnpe-agent.b64"
powershell -NoProfile -Command "[IO.File]::WriteAllBytes('%DIR%\gnpe-agent.ps1', [Convert]::FromBase64String((Get-Content '%TEMP%\gnpe-agent.b64' -Raw)))"
del "%TEMP%\gnpe-agent.b64"
netsh http add urlacl url=http://+:8766/ user=%USERNAME% >nul 2>&1
netsh advfirewall firewall delete rule name="GNPE Agent JSON" >nul 2>&1
netsh advfirewall firewall add rule name="GNPE Agent JSON" dir=in action=allow protocol=TCP localport=8766 remoteip=192.168.8.0/24 >nul
schtasks /end /tn "GNPE Agent T490" >nul 2>&1
schtasks /create /tn "GNPE Agent T490" /tr "powershell -NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File \"%DIR%\gnpe-agent.ps1\"" /sc onlogon /rl highest /f >nul
schtasks /run /tn "GNPE Agent T490" >nul
timeout /t 3 >nul
powershell -NoProfile -Command "try { (Invoke-WebRequest http://localhost:8766/ -UseBasicParsing -TimeoutSec 5).Content } catch { 'AGENT NIE ODPOWIADA: ' + $_.Exception.Message }"
echo.
echo Gotowe.
pause
