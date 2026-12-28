# touch.py (IOSRUN_DEVICE=its folder, else devices/duo): unlock, open Settings, scroll, open General; how soon each showed its first frame. Needs a boot with IOSRUN_FRAMES=1 at the lock or home screen.
import os; os.environ.setdefault('IOSRUN_DEVICE', os.path.expanduser('~/ios-native/devices/duo'))
import subprocess,time,sys
import os; R=os.path.expanduser('~/ios-native/'); n=0
def frames(): return open(os.environ['IOSRUN_DEVICE']+'/run.log','rb').read().count(b'iosrun: frame')
def shot():
    global n; subprocess.run([R+'build/view',R+f'build/a{n}.ppm'],stdout=subprocess.DEVNULL); subprocess.run(['magick',R+f'build/a{n}.ppm','-resize','18%',R+f'build/a{n}.png']); n+=1
def act(name,*a,wait=5):
    f=frames(); t=time.time(); subprocess.run([R+'build/view',*map(str,a)]); first=None
    while time.time()-t<wait:
        if first is None and frames()>f: first=time.time()-t
        time.sleep(.02)
    print(f'{name}: first frame {first and round(first,2)} s, {frames()-f} frames'); shot()
act('unlock 200 ms','touch',.5,.995,.5,.3,200,wait=4); act('Settings','touch',.5,.86,wait=9); act('scroll','touch',.5,.8,.5,.3,200,wait=4); act('scroll back','touch',.5,.4,.5,.9,200,wait=4); act('General','touch',.4,.727,wait=5)
subprocess.run(['magick']+[R+f'build/a{i}.png' for i in range(n)]+['+append','-resize','25%',R+'build/a.png'])
