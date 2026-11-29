import numpy as np, colorsys, sys, os
from PIL import Image
base = sys.argv[1]; texl = sys.argv[2]; outdir = sys.argv[3]
os.makedirs(outdir, exist_ok=True)
feat = np.load(base+'_feat.npy'); landf = np.load(base+'_landf.npy')
H, W = 64, 128
lats = 90-(np.arange(H)+0.5)*180/H
lons = -180+(np.arange(W)+0.5)*360/W
s = landf.shape[1]//W
landfrac = np.array([[landf[j*s:(j+1)*s, i*s:(i+1)*s].mean() for i in range(W)] for j in range(H)])
land = landfrac > 0.4
C = dict(
 ice=(230,240,255), desert=(255,194,61), red=(222,102,40), ochre=(214,160,58),
 savanna=(168,196,58), prairie=(120,190,64), tundra=(138,150,104),
 rain=(16,160,64), temperate=(60,176,74), taiga=(31,122,90),
 snow=(240,246,255), snowforest=(196,218,210), seaice=(170,200,232),
 ocean_t=(11,61,145), ocean_m=(10,47,112), ocean_p=(12,36,72), shelf=(22,84,168))
biome = np.empty((H,W), dtype=object)
for j in range(H):
  for i in range(W):
    la = lats[j]
    if not land[j,i]:
      biome[j,i] = 'ocean'; continue
    r,g,b,_,_ = feat[j,i]
    h,sat,v = colorsys.rgb_to_hsv(r/255,g/255,b/255); h*=360
    A = abs(la)
    if (v > 0.82 and sat < 0.10) or (la < -60) or (A > 60 and v > 0.6): biome[j,i]='ice'
    elif v > 0.66: biome[j,i]='desert'
    elif v > 0.44: biome[j,i]= 'red' if h < 25 else 'ochre'
    elif A > 60 and v > 0.25: biome[j,i]='tundra'
    elif v > 0.275: biome[j,i]= 'savanna' if A < 30 else 'prairie'
    else:
      biome[j,i] = 'rain' if A < 24 else ('temperate' if A < 50 else 'taiga')
np.save(outdir+'/biome.npy', biome)
def ocean_col(j,i):
  A = abs(lats[j])
  for dj,di in ((0,1),(0,-1),(1,0),(-1,0)):
    jj,ii = j+dj,(i+di)%W
    if 0<=jj<H and land[jj,ii]: return C['shelf']
  t=min(1,max(0,(A-10)/60))
  a,b=np.array(C['ocean_t']),np.array(C['ocean_p'])
  return tuple(int(x) for x in a*(1-t)+b*t)
NH_ICE=[70,68,67,69,72,75,78,80,81,78,74,71]
SH_ICE=[-68,-70,-69,-66,-64,-62,-60,-59,-58,-59,-62,-65]
OFF=[0,0,3,10,18,30,40,40,28,14,5,1]
R=6
ocn=np.zeros((H,W))
for j in range(H):
  for i in range(W):
    jj=slice(max(0,j-R),min(H,j+R+1)); ii=[(i+d)%W for d in range(-R,R+1)]
    ocn[j,i]=1-land[jj][:,ii].mean()
def jan_line(j,i):
  lo=lons[i]
  return 40 + 18*ocn[j,i] + (8 if -15<=lo<=45 else 0)
def ell(la,lo,cla,clo,rla,rlo): return ((la-cla)/rla)**2+((lo-clo)/rlo)**2<=1
def mount_snow(m, la, lo):
  mo = m+1
  if ell(la,lo,33,88,5,13) and mo in (11,12,1,2,3,4): return True
  if ell(la,lo,46,-114,8,6) and mo in (10,11,12,1,2,3,4,5): return True
  if ell(la,lo,46.5,10,1.6,5) and mo in (12,1,2,3): return True
  if ell(la,lo,-44,-71,10,3) and mo in (5,6,7,8,9,10): return True
  return False
def day_map(m):
  img = np.zeros((H,W,3),dtype=np.uint8)
  for j in range(H):
    for i in range(W):
      la, lo = lats[j], lons[i]; bm = biome[j,i]
      if bm=='ocean':
        ice_n = NH_ICE[m] + (8 if -25<=lo<=55 else 0)
        if la >= ice_n or la <= SH_ICE[m]: img[j,i]=C['seaice']
        else: img[j,i]=ocean_col(j,i)
        continue
      line = jan_line(j,i) + OFF[m]
      snowy = (la >= line and line < 78 and bm!='ice') or mount_snow(m, la, lo)
      if snowy: img[j,i] = C['snowforest'] if bm in ('taiga','temperate') else C['snow']
      else: img[j,i] = C[bm]
  return img
for m in range(12):
  Image.fromarray(day_map(m)).resize((1024,512),Image.NEAREST).save(f'{outdir}/day_{m+1:02d}.png')
# night: dim land + city lights
lt = np.asarray(Image.open(texl).convert('L')).astype(float)
s2 = lt.shape[1]//W
L = np.array([[np.percentile(lt[j*s2:(j+1)*s2, i*s2:(i+1)*s2], 90) for i in range(W)] for j in range(H)])
night = np.zeros((H,W,3),dtype=np.uint8)
base_land=(26,30,46); base_sea=(4,8,22)
for j in range(H):
  for i in range(W):
    if not land[j,i]: night[j,i]=base_sea; continue
    k = np.clip((L[j,i]-70)/120,0,1)
    night[j,i] = tuple(int(a*(1-k)+c*k) for a,c in zip(base_land,(255,206,96)))
Image.fromarray(night).resize((1024,512),Image.NEAREST).save(f'{outdir}/night.png')
from collections import Counter
print(Counter(biome.flatten()))
