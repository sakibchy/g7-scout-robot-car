# Probe the STM32 <-> T-SIMCam UART link for ~10 s from both ends at once (run from stm32/, needs the ST-LINK
# and the T-SIMCam on WiFi at 192.168.0.200). Raw data -> link_probe.json; analysis in hardware/probes/uart-link-*.md.
#   cd stm32 && python3 tools/probe_link.py
import subprocess, json, time, threading, urllib.request, glob, os, sys
ELF='.pio/build/bluepill/firmware.elf'
syms={}
for l in subprocess.run(['arm-none-eabi-nm',ELF],capture_output=True,text=True).stdout.splitlines():
    p=l.split()
    if len(p)==3: syms[p[2]]=int(p[0],16)
L,T,D=syms['g_link'],syms['uwTick'],syms['g_drive']
OCD=sorted(glob.glob(os.path.expanduser('~/.platformio/packages/tool-openocd*')))[0]
N=20
cmds=['init']
for i in range(N):
    cmds+= [f'echo "S {i}"', f'echo [read_memory {L} 32 19]', f'echo [read_memory {T} 32 1]', f'echo [read_memory {D} 32 4]', 'sleep 500']
regs={'USART1_SR':0x40013800,'USART1_BRR':0x40013808,'USART1_CR1':0x4001380C,'USART1_CR2':0x40013810,'USART1_CR3':0x40013814,
      'GPIOA_CRH':0x40010804,'RCC_CR':0x40021000,'RCC_CFGR':0x40021004,'RCC_APB2ENR':0x40021018,'NVIC_ISER1':0xE000E104}
for n,a in regs.items(): cmds.append(f'echo "R {n} [read_memory {a} 32 1]"')
for i in range(400): cmds.append('echo "P [read_memory 0x40010808 32 1]"')
cmds.append('shutdown')
args=[f'{OCD}/bin/openocd','-s',f'{OCD}/scripts','-f','interface/stlink.cfg','-f','target/stm32f1x.cfg']
for c in cmds: args+=['-c',c]
esp=[]
stop=False
def poll():
    while not stop:
        t=time.time()
        try: esp.append((t,json.load(urllib.request.urlopen('http://192.168.0.200/status',timeout=2))))
        except Exception as e: esp.append((t,{'err':str(e)}))
        time.sleep(0.5)
th=threading.Thread(target=poll); th.start()
t0=time.time(); out=subprocess.run(args,capture_output=True,text=True); t1=time.time()
stop=True; th.join()
lines=(out.stdout+out.stderr).splitlines()
samples=[];cur=None;regv={};pins=[]
it=iter(lines)
for l in lines:
    if l.startswith('S '): cur={'i':int(l[2:])}; samples.append(cur); cur['k']=0; continue
    if l.startswith('R '): _,n,v=l.split(); regv[n]=int(v,0); continue
    if l.startswith('P '): pins.append(int(l.split()[1],0)); continue
    if cur is not None and l.startswith('0x'):
        v=[int(x,0) for x in l.split()]
        if cur['k']==0: cur['link']=v
        elif cur['k']==1: cur['tick']=v[0]
        elif cur['k']==2: cur['drive']=v
        cur['k']+=1
json.dump({'samples':samples,'regs':regv,'pins':pins,'esp':esp,'t':[t0,t1]},open('link_probe.json','w'))
print('samples',len(samples),'regs',len(regv),'pins',len(pins),'esp',len(esp),'secs',round(t1-t0,1))
