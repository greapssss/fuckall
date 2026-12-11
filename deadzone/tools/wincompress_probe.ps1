$ErrorActionPreference = 'Stop'
$exePath = 'build/Release/DEADZONE.exe'
$data = [System.IO.File]::ReadAllBytes($exePath)
if ($data[0] -ne 0x4D -or $data[1] -ne 0x5A) { throw 'Invalid PE: MZ signature missing' }
$pe = [BitConverter]::ToInt32($data, 0x3C)
if ($data[$pe] -ne 0x50 -or $data[$pe+1] -ne 0x45 -or $data[$pe+2] -ne 0 -or $data[$pe+3] -ne 0) { throw 'Invalid PE signature' }
$sectionCount = [BitConverter]::ToUInt16($data, $pe + 6)
$optionalSize = [BitConverter]::ToUInt16($data, $pe + 20)
$table = $pe + 24 + $optionalSize
$text = $null
for ($i = 0; $i -lt $sectionCount; $i++) {
    $off = $table + 40 * $i
    $name = [System.Text.Encoding]::ASCII.GetString($data, $off, 8).TrimEnd([char]0)
    if ($name -eq '.text') {
        $rawSize = [BitConverter]::ToInt32($data, $off + 16)
        $rawPtr = [BitConverter]::ToInt32($data, $off + 20)
        $text = New-Object byte[] $rawSize
        [Array]::Copy($data, $rawPtr, $text, 0, $rawSize)
        break
    }
}
if ($null -eq $text) { throw 'PE .text section not found' }

Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class WinCompressionProbe {
    [DllImport("Cabinet.dll", SetLastError=true, EntryPoint="CreateCompressor")]
    private static extern bool CreateCompressor(uint algorithm, IntPtr alloc, out IntPtr handle);
    [DllImport("Cabinet.dll", SetLastError=true, EntryPoint="CreateDecompressor")]
    private static extern bool CreateDecompressor(uint algorithm, IntPtr alloc, out IntPtr handle);
    [DllImport("Cabinet.dll", SetLastError=true, EntryPoint="Compress")]
    private static extern bool Compress(IntPtr handle, IntPtr source, UIntPtr sourceSize, IntPtr destination, UIntPtr destinationSize, out UIntPtr compressedSize);
    [DllImport("Cabinet.dll", SetLastError=true, EntryPoint="Decompress")]
    private static extern bool Decompress(IntPtr handle, IntPtr source, UIntPtr sourceSize, IntPtr destination, UIntPtr destinationSize, out UIntPtr uncompressedSize);
    [DllImport("Cabinet.dll", SetLastError=true, EntryPoint="CloseCompressor")]
    private static extern bool CloseCompressor(IntPtr handle);
    [DllImport("Cabinet.dll", SetLastError=true, EntryPoint="CloseDecompressor")]
    private static extern bool CloseDecompressor(IntPtr handle);
    private static Exception Win32(string operation) {
        return new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error(), operation);
    }
    public static byte[] CompressAndVerify(byte[] input, uint algorithm) {
        IntPtr compressor = IntPtr.Zero, decompressor = IntPtr.Zero;
        IntPtr src = IntPtr.Zero, packed = IntPtr.Zero, restored = IntPtr.Zero;
        try {
            if (!CreateCompressor(algorithm, IntPtr.Zero, out compressor)) throw Win32("CreateCompressor");
            src = Marshal.AllocHGlobal(input.Length);
            Marshal.Copy(input, 0, src, input.Length);
            UIntPtr needed;
            bool query = Compress(compressor, src, (UIntPtr)(ulong)input.Length, IntPtr.Zero, UIntPtr.Zero, out needed);
            if (!query && Marshal.GetLastWin32Error() != 122) throw Win32("Compress size query");
            int packedSize = checked((int)needed.ToUInt64());
            if (packedSize <= 0) throw new Exception("Invalid compressed size");
            packed = Marshal.AllocHGlobal(packedSize);
            UIntPtr actual;
            if (!Compress(compressor, src, (UIntPtr)(ulong)input.Length, packed, (UIntPtr)(ulong)packedSize, out actual)) throw Win32("Compress");
            int actualSize = checked((int)actual.ToUInt64());
            byte[] compressed = new byte[actualSize];
            Marshal.Copy(packed, compressed, 0, actualSize);
            if (!CreateDecompressor(algorithm, IntPtr.Zero, out decompressor)) throw Win32("CreateDecompressor");
            IntPtr compSrc = Marshal.AllocHGlobal(actualSize);
            try {
                Marshal.Copy(compressed, 0, compSrc, actualSize);
                UIntPtr restoredNeeded;
                bool dq = Decompress(decompressor, compSrc, (UIntPtr)(ulong)actualSize, IntPtr.Zero, UIntPtr.Zero, out restoredNeeded);
                if (!dq && Marshal.GetLastWin32Error() != 122) throw Win32("Decompress size query");
                int restoredSize = checked((int)restoredNeeded.ToUInt64());
                restored = Marshal.AllocHGlobal(restoredSize);
                UIntPtr restoredActual;
                if (!Decompress(decompressor, compSrc, (UIntPtr)(ulong)actualSize, restored, (UIntPtr)(ulong)restoredSize, out restoredActual)) throw Win32("Decompress");
                if (restoredActual.ToUInt64() != (ulong)input.Length) throw new Exception("Restored length mismatch");
                byte[] roundTrip = new byte[restoredSize];
                Marshal.Copy(restored, roundTrip, 0, restoredSize);
                for (int i = 0; i < input.Length; i++)
                    if (roundTrip[i] != input[i]) throw new Exception("Round-trip byte mismatch at offset " + i);
            } finally { Marshal.FreeHGlobal(compSrc); }
            return compressed;
        } finally {
            if (restored != IntPtr.Zero) Marshal.FreeHGlobal(restored);
            if (packed != IntPtr.Zero) Marshal.FreeHGlobal(packed);
            if (src != IntPtr.Zero) Marshal.FreeHGlobal(src);
            if (decompressor != IntPtr.Zero) CloseDecompressor(decompressor);
            if (compressor != IntPtr.Zero) CloseCompressor(compressor);
        }
    }
}
'@

$targets = @(@{ Name = 'PE'; Bytes = $data }, @{ Name = '.text'; Bytes = $text })
$algorithms = @(
    @{ Id = 2; Name = 'MSZIP' },
    @{ Id = 3; Name = 'XPRESS' },
    @{ Id = 4; Name = 'XPRESS_HUFF' },
    @{ Id = 5; Name = 'LZMS' }
)
$results = @()
foreach ($target in $targets) {
    foreach ($algorithm in $algorithms) {
        $watch = [Diagnostics.Stopwatch]::StartNew()
        try {
            $packed = [WinCompressionProbe]::CompressAndVerify($target.Bytes, [uint32]$algorithm.Id)
            $watch.Stop()
            $results += [pscustomobject]@{
                Input = $target.Name
                Algorithm = $algorithm.Name
                OriginalBytes = $target.Bytes.Length
                CompressedBytes = $packed.Length
                SavedBytes = $target.Bytes.Length - $packed.Length
                RatioPercent = [Math]::Round(100.0 * $packed.Length / $target.Bytes.Length, 1)
                RoundTrip = 'PASS'
                CompressAndVerifyMs = [Math]::Round($watch.Elapsed.TotalMilliseconds, 2)
            }
        } catch {
            $watch.Stop()
            $results += [pscustomobject]@{
                Input = $target.Name
                Algorithm = $algorithm.Name
                OriginalBytes = $target.Bytes.Length
                CompressedBytes = '-'
                SavedBytes = '-'
                RatioPercent = '-'
                RoundTrip = 'UNAVAILABLE: ' + $_.Exception.Message
                CompressAndVerifyMs = [Math]::Round($watch.Elapsed.TotalMilliseconds, 2)
            }
        }
    }
}
$results | Format-Table -AutoSize
$results | ConvertTo-Json -Depth 4 | Set-Content -Encoding utf8 win-compression-results.json
if (($results | Where-Object { $_.RoundTrip -eq 'PASS' }).Count -eq 0) {
    throw 'Windows Compression API did not successfully round-trip any test'
}
