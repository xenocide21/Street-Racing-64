import sys
from desmume.emulator import DeSmuME
from desmume.controls import keymask, Keys
import ctypes, os, desmume
e=DeSmuME()
if os.environ.get("CARD"):      # a picture of a FAT card, for saving: made with BlocksDS's mkfatimg
    L=ctypes.CDLL(os.path.dirname(desmume.__file__)+"/libdesmume.so"); b=os.environ["CARD"].encode(); keep=ctypes.create_string_buffer(b)
    q=(ctypes.c_size_t*2).in_dll(L,"_Z11CFlash_PathB5cxx11"); q[0]=ctypes.addressof(keep); q[1]=len(b); ctypes.c_int.in_dll(L,"CFlash_Mode").value=1; L._Z12slot2_Change14NDS_SLOT2_TYPE(2)
    d=bytearray(open(sys.argv[1],"rb").read()); r=(ctypes.c_char*len(d)).from_buffer(d); L._ZN4DLDI8tryPatchEPvmj.argtypes=[ctypes.c_void_p,ctypes.c_size_t,ctypes.c_uint]; L._ZN4DLDI8tryPatchEPvmj(ctypes.addressof(r),len(d),int(os.environ.get("DEV","0")))
    sys.argv[1]=sys.argv[2]+"card.nds"; open(sys.argv[1],"wb").write(d)
e.open(sys.argv[1]); e.volume_set(0)
# script: list of frames:keys:shot
n=0
for k,step in enumerate(sys.argv[3:]):
    f,keys=step.split(':'); e.input.keypad_update(0)
    for q in filter(None,keys.split('+')):
        if q.startswith('t'): x,y=q[1:].split(','); e.input.touch_set_pos(int(x),int(y))
        else: e.input.keypad_add_key(keymask(getattr(Keys,'KEY_'+q)))
    if 't' not in keys: e.input.touch_release()
    for _ in range(int(f)): e.cycle(False)
    e.screenshot().save(f"{sys.argv[2]}{k}.png")
