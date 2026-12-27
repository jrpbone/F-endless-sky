"""presses keys like a player and says in words what is on the screen"""
import sys,time,ctypes,subprocess
from ctypes import wintypes
from PIL import ImageGrab
u=ctypes.windll.user32
u.SetProcessDPIAware()
def key(k,hold=.08):
    v={'esc':27,'enter':13}.get(k) or u.VkKeyScanW(ord(k))&255;s=u.MapVirtualKeyW(v,0);u.keybd_event(v,s,0,0);time.sleep(hold);u.keybd_event(v,s,2,0);time.sleep(.2)
def look(n):
    im=ImageGrab.grab().convert('RGB');im.save(f'shots/{n}.png');h=u.FindWindowW('SDL_app',None);r=wintypes.RECT();u.GetClientRect(h,ctypes.byref(r))
    t=subprocess.run(['tesseract',f'shots/{n}.png','-','--psm','11'],capture_output=True,text=True,errors='ignore').stdout.split()
    g=im.resize((4,3)).convert('L').tobytes()
    print(f'## {n}: screen {im.size}, window {r.right}x{r.bottom}, front {u.GetForegroundWindow()==h}, light {list(g)}, text: '+' '.join(t)[:700],flush=True)
def tap(w):
    im=ImageGrab.grab().convert('L');im.resize((im.width*2,im.height*2)).save('tap.png')
    for l in subprocess.run(['tesseract','tap.png','-','--psm','11','tsv'],capture_output=True,text=True,errors='ignore').stdout.splitlines():
        c=l.split('\t')
        if len(c)>11 and w.lower() in c[11].lower():
            x,y=(int(c[6])+int(c[8])//2)//2,(int(c[7])+int(c[9])//2)//2;u.SetCursorPos(x-9,y);time.sleep(.1);u.SetCursorPos(x,y);time.sleep(.2);u.mouse_event(2,0,0,0,0);time.sleep(.1);u.mouse_event(4,0,0,0,0);print('## clicked',w,x,y);return
    print('## did not find',w)
a=sys.argv[1:]
while a:
    c=a.pop(0)
    if c=='key':key(a.pop(0))
    elif c=='hold':key(a.pop(0),float(a.pop(0)))
    elif c=='wait':time.sleep(float(a.pop(0)))
    elif c=='look':look(a.pop(0))
    elif c=='click':
        x,y=float(a.pop(0)),float(a.pop(0));u.SetCursorPos(int(x*u.GetSystemMetrics(0)),int(y*u.GetSystemMetrics(1)));time.sleep(.15);u.mouse_event(2,0,0,0,0);time.sleep(.08);u.mouse_event(4,0,0,0,0);time.sleep(.15)
    elif c=='tap':tap(a.pop(0))
    elif c=='front':
        h=u.FindWindowW('SDL_app',None);u.ShowWindow(h,3);u.SetForegroundWindow(h);time.sleep(1)
