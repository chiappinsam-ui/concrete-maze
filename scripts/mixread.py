import re,loud
def read(wav,log):
    x,r=loud.rd(wav); R=[]
    for m in re.finditer(r'MIX (\w+) ([\d.]+) ([\d.]+)',open(log,errors='ignore').read()):
        a=float(m[2]); b=a+float(m[3]); y=x[int(a*r):int(b*r)]
        if len(y)>r//2: q=loud.meas(y,r); R.append('%-16s loudest %6.1f  average %6.1f  peak %5.1f'%(m[1],q[0],q[2],q[3]))
    return R
