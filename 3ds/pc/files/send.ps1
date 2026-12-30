# Shows a QR code for FBI and hands FunkinPSX.cia to the 3DS over the home network.
# Nothing is uploaded anywhere: this PC sends the file straight to the 3DS.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$cia = Join-Path (Split-Path -Parent $root) 'FunkinPSX.cia'
# The app comes in two zips, half in each. The first start puts the halves together.
$one = "$cia.part1"; $two = "$cia.part2"
if ((Test-Path -LiteralPath $one) -and (Test-Path -LiteralPath $two)) {
    Write-Host 'Putting the two halves of the app together. This takes a moment...'
    $out = [IO.File]::Open($one, 'Open', 'ReadWrite')
    try {
        # part 2 starts at this place, also when an earlier try was cut off
        $out.SetLength(419430400); $null = $out.Seek(0, 'End')
        $in = [IO.File]::OpenRead($two)
        try { $in.CopyTo($out, 4194304) } finally { $in.Close() }
    } finally { $out.Close() }
    if (Test-Path -LiteralPath $cia) { Remove-Item -LiteralPath $cia }
    Move-Item -LiteralPath $one -Destination $cia
    Remove-Item -LiteralPath $two
} elseif ((Test-Path -LiteralPath $one) -or (Test-Path -LiteralPath $two)) {
    Write-Host 'One half of the app is missing. Extract both zips into the same folder, then start this again.'
    exit 1
}
if (-not (Test-Path -LiteralPath $cia)) {
    Write-Host 'FunkinPSX.cia is missing. Extract both zips into the same folder first, then start this again.'
    exit 1
}
# The address this PC uses on the home network (this sends no data)
$ip = $null
try {
    $s = New-Object Net.Sockets.Socket ([Net.Sockets.AddressFamily]::InterNetwork), ([Net.Sockets.SocketType]::Dgram), ([Net.Sockets.ProtocolType]::Udp)
    $s.Connect('192.0.2.1', 9)
    $ip = $s.LocalEndPoint.Address.ToString()
    $s.Close()
} catch { }
if (-not $ip) { Write-Host 'This PC is not connected to a network.'; exit 1 }

$listener = $null
foreach ($port in 8080, 8181, 8282, 9090) {
    try {
        $listener = New-Object Net.Sockets.TcpListener ([Net.IPAddress]::Any), $port
        $listener.Start()
        break
    } catch { $listener = $null }
}
if (-not $listener) { Write-Host 'No free port was found.'; exit 1 }
$url = "http://${ip}:$port/FunkinPSX.cia"

function Send-Head($stream, $status, $type, $length) {
    $h = "HTTP/1.1 $status`r`nContent-Type: $type`r`nContent-Length: $length`r`nConnection: close`r`n`r`n"
    $b = [Text.Encoding]::ASCII.GetBytes($h)
    $stream.Write($b, 0, $b.Length)
}

Write-Host "Address: $url"
Write-Host 'Your browser shows the QR code. Leave this window open until the 3DS is done.'
Write-Host 'If Windows asks about the network, choose Allow.'
Write-Host ''
if (-not $env:SEND_NO_BROWSER) { Start-Process "http://${ip}:$port/" }

$buf = New-Object byte[] 65536
while ($true) {
    while (-not $listener.Pending()) { Start-Sleep -Milliseconds 50 }
    $c = $listener.AcceptTcpClient()
    try {
        $c.ReceiveTimeout = 2000
        $c.SendTimeout = 60000
        $st = $c.GetStream()
        $req = ''
        while ($req.IndexOf("`r`n`r`n") -lt 0 -and $req.Length -lt 16384) {
            $n = $st.Read($buf, 0, $buf.Length)
            if ($n -le 0) { break }
            $req += [Text.Encoding]::ASCII.GetString($buf, 0, $n)
        }
        $p = $req.Split(' ')
        if ($p.Length -lt 2) { continue }
        $body = $p[0] -ne 'HEAD'
        $path = $p[1].Split('?')[0]
        if ($path -eq '/FunkinPSX.cia') {
            $f = [IO.File]::OpenRead($cia)
            try {
                Send-Head $st '200 OK' 'application/octet-stream' $f.Length
                if ($body) {
                    Write-Host 'The 3DS is downloading...'
                    $sent = 0L; $shown = 0
                    while (($n = $f.Read($buf, 0, $buf.Length)) -gt 0) {
                        $st.Write($buf, 0, $n)
                        $sent += $n
                        $pct = [int][Math]::Floor($sent * 100 / $f.Length)
                        if ($pct -ge $shown + 10) { $shown = $pct; Write-Host "  $pct%" }
                    }
                    Write-Host 'All sent. You can close this window when FBI says it is done.'
                }
            } finally { $f.Close() }
        } elseif ($path -eq '/' -or $path -eq '/qrcode.js') {
            if ($path -eq '/') {
                $t = [IO.File]::ReadAllText((Join-Path $root 'page.html')).Replace('%URL%', $url); $type = 'text/html; charset=utf-8'
            } else { $t = [IO.File]::ReadAllText((Join-Path $root 'qrcode.js')); $type = 'text/javascript; charset=utf-8' }
            $d = [Text.Encoding]::UTF8.GetBytes($t)
            Send-Head $st '200 OK' $type $d.Length
            if ($body) { $st.Write($d, 0, $d.Length) }
        } else { Send-Head $st '404 Not Found' 'text/plain' 0 }
        $st.Flush()
        $c.Client.Shutdown([Net.Sockets.SocketShutdown]::Send)
    } catch {
        if ($path -eq '/FunkinPSX.cia') { Write-Host "The transfer stopped: $($_.Exception.Message)" }
    } finally { $c.Close(); $path = '' }
}
