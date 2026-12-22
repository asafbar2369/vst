"""Compose 64 independent presets for the internal companion oscillator bank.
Source 1, MSB 1 denotes local generated waves, not physical card data.
"""
from pathlib import Path
import csv
root=Path(__file__).parent
# Name, oscillator IDs, envelope (A/D/S/R), cutoff, env sweep, resonance, FX return
families=[
("Cinematic pad", "Blue Hour|Faded Bloom|Overcast|Late Train|Northern Glow|Low Horizon|Felt Sky", [0,2,6,10],(61,76,79,74),49,23,12,60),
("Digital strings","Rosin|Slow Bow|Ice Quartet|High Clouds|Sea Silk|Wide Section|Film Cello",[2,3,8,1],(48,66,80,60),57,26,8,43),
("Atmosphere","After Rain|Wet Pavement|Low Light|Glass Atrium|Spiral Stair|Soft Focus|Grey Coast",[10,7,4,0],(70,83,73,79),52,17,19,68),
("Electric piano","Linen Keys|Night Shift|FM Velvet|Porch Light|Satin Keys|First Take|City Lights",[4,11,5,7],(0,79,6,49),61,27,6,32),
("Digital bells","Thin Glass|Tin Star|Porcelain|Quartz|Tiny Planets|Tower Clock|Bell Orchard",[7,11,5,0],(0,73,0,70),69,24,11,59),
("Synth brass","Open Horns|Golden Line|Stadium|Short Stabs|Foil Section|Pocket Brass|Tall Windows",[3,2,9,8],(18,53,61,31),47,42,14,25),
("Lead","Northbound|Torch|Silk Solo|Arcade|Flat Top|Turn Signal|River Bend",[8,1,3,0],(5,54,81,40),55,27,19,29),
("Digital bass","Sidechain|Big Steps|Pitch Black|Club Rubber|Deep End|Wire Bass|Midnight Run",[9,4,1,0],(0,53,54,25),39,35,22,9),
("Soundscape","April Mist|Lighthouse|Open Circuit|Night Ferries|Pale Ember|Night Garden|Sunday Fog",[6,10,8,7],(64,90,85,81),50,18,15,69)]
patches=[];rows=[]
for group,(cat,names,osc,env,cut,sweep,res,wet) in enumerate(families):
 for n,name in enumerate(names.split('|')+(['First Snow'] if group==0 else [])):
  i=len(patches);p=bytearray(384);p[:16]=name.encode('ascii').ljust(16);p[16]=89
  p[17:35]=bytes([0,127]*4+[2,2,14,int(group==6),1,int(group==6),1,28+n,7 if n%3==1 else 15,1])
  p[35:42]=bytes([0,15,4,1,15,1,15])
  p[42:50]=bytes([0,36,0,0,0,0,2,0])
  p[50:68]=bytes([0,0,0,0,0,0,int(group!=7),int(group in (0,2,4,6,8)),1,wet,2,30,65,32,3,50,40,80])
  p[68:77]=bytes([15]*6+[2,27,26])
  p[77:95]=bytes([112,33,106,42,118,39,64,2+n%4,36+n*4,65+n,55,49,group%6,18,6,12,39+n*3,56])
  for j in range(4):
   b=bytearray(72);b[:14]=bytes([n%3,1,71+j,21,58,0,1,1,17+n*2+j,0,50,0,1,0])
   wave=osc[j] if n%3!=2 or j!=1 else (osc[j]+n)%11
   shift=[0,0,-12,12][j] + (-12 if group==7 else 0)
   if group in (3,4):shift=[0,0,12,0][j]
   if j==3 and n in (1,3,5):shift=7
   b[14:27]=bytes([1,1,wave,48+shift,[50,45-n,53+n,51][j],0,12,1,0,50+(j if group not in (3,4,7) else 0),50,64,58])
   b[27:36]=bytes([50,50,10,50,0,50,0,0,50])
   b[36:55]=bytes([2,cut+n-3,res+n,24,61,1,50+(j*4 if group in (0,2,8) else 0),50+sweep,76,50,10,16 if group==5 else 0,100,48+n,35,61,21,61,0])
   b[55:65]=bytes([0,60,10,[97,65,47,32][j],57,1,50+(j*4 if group in (0,2,8) else 0),80,50,10])
   a,dec,s,r=env
   b[65:72]=bytes([min(a+n+(j*4 if a>=45 else 0),99),100,dec-(13 if j>1 else 0),s,67,max(0,s-3),r+n])
   p[96+j*72:168+j*72]=b
  patches.append(p);rows.append([f'{i//8+1}{i%8+1}',name,cat])
assert len(patches)==64
out=bytearray()
for i,p in enumerate(patches):
 assert len(p)==384 and max(p)<128
 for k in range(0,384,128):
  addr=81920+i*384+k;data=bytes([addr>>14,(addr>>7)&127,addr&127])+p[k:k+128]
  out+=bytes([240,65,16,61,18])+data+bytes([-sum(data)&127,247])
# Retired from the instrument in 0.5.6. Kept as the fixed test bank for regression renders.
docs=root.parents[2]/'Docs'
(docs/'Original.syx').write_bytes(out)
with (docs/'Original.csv').open('w',newline='') as f:
 w=csv.writer(f);w.writerow(['Slot','Name','Family']);w.writerows(rows)
