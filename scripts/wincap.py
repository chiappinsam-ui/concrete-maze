
import ctypes,ctypes.wintypes as w,numpy as np
u=ctypes.windll.user32; g=ctypes.windll.gdi32; u.SetProcessDPIAware()
for f,a,rt in((u.GetDC,[w.HWND],w.HDC),(u.GetWindowDC,[w.HWND],w.HDC),(g.CreateCompatibleDC,[w.HDC],w.HDC),(g.CreateCompatibleBitmap,[w.HDC,ctypes.c_int,ctypes.c_int],w.HBITMAP),(g.SelectObject,[w.HDC,w.HGDIOBJ],w.HGDIOBJ),(u.PrintWindow,[w.HWND,w.HDC,w.UINT],w.BOOL),(g.GetDIBits,[w.HDC,w.HBITMAP,w.UINT,w.UINT,ctypes.c_void_p,ctypes.c_void_p,w.UINT],ctypes.c_int),(u.PostMessageW,[w.HWND,w.UINT,w.WPARAM,w.LPARAM],w.BOOL)): f.argtypes=a; f.restype=rt
def find(pid):
    out=[]
    @ctypes.WINFUNCTYPE(w.BOOL,w.HWND,w.LPARAM)
    def cb(h,l):
        p=w.DWORD(); u.GetWindowThreadProcessId(h,ctypes.byref(p))
        if p.value==pid and u.IsWindowVisible(h): out.append(h)
        return True
    u.EnumWindows(cb,0); return out[0] if out else None
def cap(h,path,bpy):
    r=w.RECT(); u.GetClientRect(h,ctypes.byref(r)); W,H=r.right,r.bottom; dc=u.GetDC(h); m=g.CreateCompatibleDC(dc); b=g.CreateCompatibleBitmap(dc,W,H); g.SelectObject(m,b); u.PrintWindow(h,m,3)
    bi=np.zeros(10,np.int32); bi[0]=40; bi[1]=W; bi[2]=H; bi[3]=1|(32<<16); buf=np.empty(W*H*4,np.uint8); g.GetDIBits(m,b,0,H,buf.ctypes.data,bi.ctypes.data,0); a=buf.reshape(H,W,4)[:,:,[2,1,0,3]].astype(np.float32)/255; a[:,:,3]=1
    i=bpy.data.images.new('cap',W,H); i.pixels.foreach_set(a.ravel()); i.filepath_raw=path; i.file_format='JPEG'; i.save(); bpy.data.images.remove(i); return W,H,float(a[:,:,:3].mean())
def click(h,x,y):
    l=(y<<16)|x; u.PostMessageW(h,0x200,0,l); u.PostMessageW(h,0x201,1,l); u.PostMessageW(h,0x202,0,l)
def key(h,vk,down): sc=u.MapVirtualKeyW(vk,0); u.PostMessageW(h,0x100 if down else 0x101,vk,(1|sc<<16) if down else (1|sc<<16|3<<30))
