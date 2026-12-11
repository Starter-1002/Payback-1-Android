# Dibuja las texturas de cubo y vistas cenitales de los mapas del IPA de Payback (iOS), sin emulador.
# Formato de cubo deducido con las notas de re-payback (formato Amiga/Mac) y verificado con estos datos.
import sys, os, struct, numpy as np
from PIL import Image
ROOT=os.environ.get('PAYBACK_ROOT','/tmp/ipa/Payload/Payback.app')
D=ROOT+'/Data'
def dat(n):
    b=open(D+'/Additional/'+n,'rb').read(); L=struct.unpack('<I',b[:4])[0]; assert L==len(b)-4; return b[4:]
# paleta: _MainPaletteRGB32 (0x285fa4): u32 0x01000000 + 256 x (R,G,B) con el valor en el byte alto
exe=open(ROOT+'/Payback','rb').read()
pv=struct.unpack_from('<771I',exe,0x285fa4-0x1000+4)
PAL=np.array([[pv[3*i+k]>>24 for k in range(3)] for i in range(256)],dtype=np.uint8)
TEX=np.frombuffer(dat('CubeTextureData.dat')[:590*4096],dtype=np.uint8).reshape(590,64,64)
CUBES=np.frombuffer(dat('Cubes.dat'),dtype=np.uint8).reshape(-1,3,20)
def face(c,i): return int(c[10+2*i])|int(c[11+2*i])<<8
def atlas(path,cols=30):
    rows=(590+cols-1)//cols; im=np.zeros((rows*64,cols*64,3),np.uint8)
    for t in range(590): r,c=divmod(t,cols); im[r*64:r*64+64,c*64:c*64+64]=PAL[TEX[t]]
    Image.fromarray(im).save(path)
def render(n,path,px=8):
    cells=np.frombuffer(open(D+'/Maps/%d.csr'%n,'rb').read(),dtype='<u2').reshape(128,128)  # [fila][col]
    im=np.zeros((128*px,128*px,3),np.uint8)
    for y in range(128):
        for x in range(128):
            st=CUBES[cells[y,x]]; col=None
            for k in (2,1,0):                      # el cubo visible mas alto con pendiente != 0
                c=st[k]
                if c[8]!=0:
                    f=face(c,0); t=f&0xfff; flip=f>>15
                    if f!=0 and t<590:
                        s=TEX[t][::64//px,::64//px]
                        if flip: s=s[:,::-1]
                        col=PAL[s]; break
            if col is not None: im[y*px:(y+1)*px,x*px:(x+1)*px]=col
    Image.fromarray(im).save(path)
if __name__=='__main__':
    out=sys.argv[1] if len(sys.argv)>1 else '.'
    atlas(out+'/atlas_texturas_cubo.png')
    for n in [int(a) for a in sys.argv[2:]] or [0]:
        render(n,out+'/mapa_%d.png'%n)
