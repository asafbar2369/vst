"""Read only a complete, local JD-800 bank. Report modeled settings without copying any PCM."""
from pathlib import Path
import sys,csv
d=Path(__file__).resolve().parents[1]
b=[None]*24576
for msg in Path(sys.argv[1]).read_bytes().split(b'\xf7'):
 if not msg:continue
 assert msg[:2]==bytes([240,65]) and msg[3:5]==b'=\x12' and sum(msg[5:])%128==0
 pos=msg[5]*16384+msg[6]*128+msg[7]-81920
 if 0<=pos<len(b):b[pos:pos+len(msg)-9]=msg[8:-1]
assert len(b)==24576 and None not in b
def delay(v):return round(.1*(v+1) if v<50 else 5+.5*(v-49) if v<60 else 10+v-59 if v<90 else 40+10*(v-89) if v<106 else 200+20*(v-105),2)
def on(v):return 'on' if v else 'off'
with (d/'QA/Effects.csv').open('w',newline='') as f:
 w=csv.writer(f);w.writerow('slot patch B_order chorus delay reverb chorus_Hz chorus_base_ms chorus_sweep_ms delay_C_ms delay_L_ms delay_R_ms predelay_ms reverb_time_index B_balance'.split())
 for i in range(64):
    p=b[i*384:i*384+384];e=p[50:95]
    order=['CDR','CRD','DCR','DRC','RCD','RDC'][e[1]]
    base=delay(e[36]) if e[36]<60 else 10+min(e[36],99)-59
    w.writerow([str(i//8+1)+str(i%8+1),bytes(p[:16]).decode().strip(),order]+[on(e[6+order.index(ch)]) for ch in 'CDR']+[round(.1+e[34]*.1,1),base,round(8*(2**(e[35]/100)-1),2),delay(e[27]),delay(e[29]),delay(e[31]),e[40],e[43],e[9]])

