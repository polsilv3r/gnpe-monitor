# GNPE agent for ThinkPad T490 - serves status JSON on LAN port 8766
$ErrorActionPreference = 'SilentlyContinue'
$listener = New-Object System.Net.HttpListener
$listener.Prefixes.Add('http://+:8766/')
$listener.Start()
while ($listener.IsListening) {
  $ctx = $listener.GetContext()
  try {
    $os = Get-CimInstance Win32_OperatingSystem
    $cs = Get-CimInstance Win32_ComputerSystem
    $disk = Get-CimInstance Win32_LogicalDisk -Filter "DeviceID='C:'"
    $disk2 = Get-CimInstance Win32_LogicalDisk | Where-Object { $_.DriveType -eq 3 -and $_.DeviceID -ne 'C:' } | Select-Object -First 1
    $bat = Get-CimInstance Win32_Battery | Select-Object -First 1
    $cpu = (Get-CimInstance Win32_PerfFormattedData_PerfOS_Processor -Filter "Name='_Total'").PercentProcessorTime
    $uptime = [int]((Get-Date) - $os.LastBootUpTime).TotalSeconds
    $data = [ordered]@{
      name = $env:COMPUTERNAME
      uptime_s = $uptime
      cpu_pct = [int]$cpu
      ram_free_gb = [math]::Round($os.FreePhysicalMemory / 1MB, 2)
      ram_total_gb = [math]::Round($cs.TotalPhysicalMemory / 1GB, 1)
      disk_free_gb = [math]::Round($disk.FreeSpace / 1GB, 1)
      disk2_letter = if ($disk2) { $disk2.DeviceID } else { $null }
      disk2_free_gb = if ($disk2) { [math]::Round($disk2.FreeSpace / 1GB, 1) } else { $null }
      battery_pct = if ($bat) { [int]$bat.EstimatedChargeRemaining } else { $null }
      battery_charging = if ($bat) { [int]$bat.BatteryStatus -in 2,6,7,8,9 } else { $null }
    }
    $json = $data | ConvertTo-Json -Compress
    $bytes = [Text.Encoding]::UTF8.GetBytes($json)
    $ctx.Response.ContentType = 'application/json'
    $ctx.Response.OutputStream.Write($bytes, 0, $bytes.Length)
  } catch {
    $ctx.Response.StatusCode = 500
  } finally {
    $ctx.Response.Close()
  }
}
