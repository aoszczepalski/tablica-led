import numpy as np, colorsys, sys
from PIL import Image
from global_land_mask import globe
tex = np.asarray(Image.open(sys.argv[1]).convert('RGB')).astype(float)
TH, TW = tex.shape[:2]
lons_f = -180 + (np.arange(TW)+0.5)*360/TW
lats_f = 90 - (np.arange(TH)+0.5)*180/TH
LON, LAT = np.meshgrid(lons_f, np.clip(lats_f,-89.9,89.9))
landf = globe.is_land(LAT, LON)
np.save(sys.argv[2]+'_landf.npy', landf)
W,H=128,64; s=TW//W
feat=np.zeros((H,W,5))
for j in range(H):
  for i in range(W):
    blk=tex[j*s:(j+1)*s, i*s:(i+1)*s].reshape(-1,3)
    m=landf[j*s:(j+1)*s, i*s:(i+1)*s].reshape(-1)
    frac=m.mean()
    sel=blk[m] if m.sum()>0 else blk
    r,g,b=sel.mean(0)
    feat[j,i]=[r,g,b,frac,0]
np.save(sys.argv[2]+'_feat.npy',feat)
def show(name,lat,lon):
  j=int((90-lat)/180*H); i=int((lon+180)/360*W)
  r,g,b,f,_=feat[j,i]; h,sat,v=colorsys.rgb_to_hsv(r/255,g/255,b/255)
  print(f"{name:12s} rgb=({r:.0f},{g:.0f},{b:.0f}) h={h*360:.0f} s={sat:.2f} v={v:.2f} land={f:.2f}")
for n,la,lo in [('Sahara',23,10),('Amazon',-5,-60),('Congo',0,22),('Siberia',60,100),('Kanada',55,-100),('Plains',40,-100),('Europa',50,10),('Indie',22,78),('Australia',-25,133),('Gobi',43,105),('Kazach',48,68),('Pampa',-35,-62),('Grenlandia',72,-40),('Tybet',33,88),('Sahel',14,10),('Afr.Wsch',-5,35),('Arabia',22,47),('Syb.N',70,100),('Jakucja',63,130),('Indonezja',0,113),('Chiny',30,112),('Meksyk',25,-105),('Antarktyda',-80,0),('Kalahari',-24,22),('Atacama',-23,-69),('USA_SW',35,-112),('Iran',32,55)]:
  show(n,la,lo)
