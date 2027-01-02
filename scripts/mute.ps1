# Mutes the given programs in the Windows volume mixer while they run, so tests make no noise. mute.ps1 <seconds> <name>
param([int]$Secs=600,[string]$Name='UnrealEditor-Win64-DebugGame')
Add-Type -TypeDefinition @'
using System;using System.Runtime.InteropServices;
[ComImport,Guid("BCDE0395-E52F-467C-8E3D-C4579291692E")] class En{}
[Guid("A95664D2-9614-4F35-A746-DE8DB63617E6"),InterfaceType(1)] interface IEn{int a();int GetDefaultAudioEndpoint(int f,int r,out IDev d);}
[Guid("D666063F-1587-4E43-81F1-B948E807363F"),InterfaceType(1)] interface IDev{int Activate(ref Guid i,int c,IntPtr p,[MarshalAs(UnmanagedType.IUnknown)] out object o);}
[Guid("77AA99A0-1BD6-484F-8BC7-2C654C9A9B6F"),InterfaceType(1)] interface IMgr{int a();int b();int GetSessionEnumerator(out IEnum e);}
[Guid("E2F5BB11-0570-40CA-ACDD-3AA01277DEE8"),InterfaceType(1)] interface IEnum{int GetCount(out int n);int GetSession(int i,out ICtl c);}
[Guid("bfb7ff88-7239-4fc9-8fa2-07c950be9c6d"),InterfaceType(1)] interface ICtl{int a();int b();int c();int d();int e();int f();int g();int h();int i();int j();int k();int GetProcessId(out uint p);}
[Guid("87CE5498-68D6-44E5-9215-6DA47EF883D8"),InterfaceType(1)] interface IVol{int a();int b();int SetMute([MarshalAs(UnmanagedType.Bool)] bool m,ref Guid g);}
public class Mut{public static int Go(int[] pids){int k=0;IDev d;((IEn)new En()).GetDefaultAudioEndpoint(0,1,out d);Guid g=new Guid("77AA99A0-1BD6-484F-8BC7-2C654C9A9B6F");object o;d.Activate(ref g,23,IntPtr.Zero,out o);IEnum e;((IMgr)o).GetSessionEnumerator(out e);int n;e.GetCount(out n);for(int i=0;i<n;i++){ICtl c;e.GetSession(i,out c);uint p;c.GetProcessId(out p);if(Array.IndexOf(pids,(int)p)>=0){Guid z=Guid.Empty;((IVol)c).SetMute(true,ref z);k++;}}return k;}}
'@
$t=Get-Date; while(((Get-Date)-$t).TotalSeconds -lt $Secs){ $p=@(Get-Process -Name $Name -ErrorAction SilentlyContinue | % Id); if($p.Count){ try{ $k=[Mut]::Go([int[]]$p); if($k){ "muted $k" | Out-File "$PSScriptRoot\mute.log" } }catch{ "$_" | Out-File "$PSScriptRoot\mute.log" } }; Start-Sleep -Milliseconds 250 }
