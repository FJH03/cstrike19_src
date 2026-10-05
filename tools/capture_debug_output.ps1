# ===========================================================================
#  [CSGO2019] Capture OutputDebugString (DBWIN_BUFFER protocol)
#
#  用途：Source 引擎在无控制台时把 Msg/Warning/Error 写到调试输出。这个脚本
#  当"调试器"接收端，把内容打到 stdout（可重定向到文件），配合启动游戏抓日志。
#
#  用法:
#    powershell -NoProfile -File tools\capture_debug_output.ps1 -Seconds 120
#    （另开一个窗口启动游戏）
# ===========================================================================
param(
    [int]$Seconds = 60,
    [int]$PidFilter = 0
)

Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
using System.Text;

public static class DbgWin
{
    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern IntPtr CreateFileMapping(IntPtr hFile, IntPtr lpAttributes, uint flProtect,
        uint dwMaximumSizeHigh, uint dwMaximumSizeLow, string lpName);
    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern IntPtr MapViewOfFile(IntPtr hFileMappingObject, uint dwDesiredAccess,
        uint dwFileOffsetHigh, uint dwFileOffsetLow, UIntPtr dwNumberOfBytesToMap);
    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern IntPtr CreateEvent(IntPtr lpEventAttributes, bool bManualReset,
        bool bInitialState, string lpName);
    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern bool SetEvent(IntPtr hEvent);
    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern uint WaitForSingleObject(IntPtr hHandle, uint dwMilliseconds);
    [DllImport("kernel32.dll")]
    public static extern bool UnmapViewOfFile(IntPtr lpBaseAddress);
    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern bool CloseHandle(IntPtr hObject);

    public static IntPtr Buffer = IntPtr.Zero;
    public static IntPtr BufferReady = IntPtr.Zero;
    public static IntPtr DataReady = IntPtr.Zero;
    public static IntPtr View = IntPtr.Zero;

    public static void Init()
    {
        Buffer = CreateFileMapping(new IntPtr(-1), IntPtr.Zero, 0x04, 0, 4096, "DBWIN_BUFFER");
        View = MapViewOfFile(Buffer, 0x0004, 0, 0, new UIntPtr(4096));
        BufferReady = CreateEvent(IntPtr.Zero, false, false, "DBWIN_BUFFER_READY");
        DataReady = CreateEvent(IntPtr.Zero, false, false, "DBWIN_DATA_READY");
    }

    public static string ReadLine(out uint pid)
    {
        pid = 0;
        if (WaitForSingleObject(DataReady, 250) != 0)
            return null;
        pid = (uint)Marshal.ReadInt32(View);
        int len = 0;
        while (len < 4092 && Marshal.ReadByte(View, 4 + len) != 0)
            len++;
        byte[] bytes = new byte[len];
        Marshal.Copy(new IntPtr(View.ToInt64() + 4), bytes, 0, len);
        SetEvent(BufferReady);
        return Encoding.Default.GetString(bytes);
    }
}
"@

[DbgWin]::Init()
# 先声明"缓冲区就绪"，否则 OutputDebugString 不会写进来。
[DbgWin]::SetEvent([DbgWin]::BufferReady) | Out-Null
$deadline = (Get-Date).AddSeconds($Seconds)
while ((Get-Date) -lt $deadline) {
    $pidOut = 0
    $line = [DbgWin]::ReadLine([ref]$pidOut)
    if ($null -ne $line -and $line.Length -gt 0) {
        if ($PidFilter -eq 0 -or $pidOut -eq $PidFilter) {
            Write-Output ("[{0}] {1}" -f $pidOut, $line)
        }
    }
}
