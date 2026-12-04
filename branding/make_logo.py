import math
ACC="#C2FF3D"
cx,cy,r=128,128,84
g=42
def ring_path(cx=cx,cy=cy,r=r):
    x1=cx+r*math.cos(math.radians(-g)); y1=cy+r*math.sin(math.radians(-g))
    x2=cx+r*math.cos(math.radians(g)); y2=cy+r*math.sin(math.radians(g))
    return f"M {x1:.2f} {y1:.2f} A {r} {r} 0 1 0 {x2:.2f} {y2:.2f}"
flat_end=cx-6; L=124
def wave_path():
    pts=[(cx-r,cy),(flat_end,cy)]
    n=260
    for i in range(1,n+1):
        t=i/n; x=flat_end+t*L
        env=(math.sin(math.pi*min(1.0,t))**2)*(1-t)**0.6
        y=cy-22*env*math.sin(2*math.pi*t*3.0)
        pts.append((x,y))
    return "M %.1f %.1f "%pts[0]+" ".join("L %.2f %.2f"%p for p in pts[1:])
RING=ring_path(); WAVE=wave_path()
def defs(glow=4):
    return f'''<defs>
<filter id="glow" x="-50%" y="-50%" width="200%" height="200%"><feGaussianBlur stdDeviation="{glow}" result="b"/><feMerge><feMergeNode in="b"/><feMergeNode in="SourceGraphic"/></feMerge></filter>
<linearGradient id="fade" gradientUnits="userSpaceOnUse" x1="{cx-r}" y1="0" x2="{flat_end+L}" y2="0"><stop offset="0" stop-color="{ACC}"/><stop offset="0.5" stop-color="{ACC}"/><stop offset="1" stop-color="{ACC}" stop-opacity="0"/></linearGradient>
</defs>'''
def mark_group(sw=7, glow=True):
    return f'''<g fill="none" stroke-linecap="round" stroke-linejoin="round" {'filter="url(#glow)"' if glow else ''}>
<path d="{RING}" stroke="{ACC}" stroke-width="{sw}"/>
<path d="{WAVE}" stroke="url(#fade)" stroke-width="{sw}"/></g>'''
def icon(size=512, bg=True):
    return f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 256 256" width="{size}" height="{size}">{defs()}
{'<rect width="256" height="256" rx="56" fill="#0A0C0F"/><rect x="1" y="1" width="254" height="254" rx="55" fill="none" stroke="#ffffff" stroke-opacity="0.06" stroke-width="2"/>' if bg else ''}
{mark_group()}</svg>'''

# ---- custom monoline wordmark: E T H E R E A L ----
# cap height H, stroke drawn as centerline paths
H=40; W=26; SP=22  # letter width, spacing
def E(x): return f"M {x+W} 0 H {x} V {H} H {x+W} M {x} {H/2} H {x+W*0.78}"
def T(x): return f"M {x} 0 H {x+W} M {x+W/2} 0 V {H}"
def Hh(x): return f"M {x} 0 V {H} M {x+W} 0 V {H} M {x} {H/2} H {x+W}"
def R(x):
    b=H*0.55; rr=b/2
    return f"M {x} {H} V 0 H {x+W-rr} A {rr} {rr} 0 0 1 {x+W-rr} {b} H {x} M {x+W-rr-1.2} {b-1.6} L {x+W} {H}"
def A(x): return f"M {x} {H} L {x+W/2} 0 L {x+W} {H}"   # crossbar-less A (lambda)
def Lr(x): return f"M {x} 0 V {H} H {x+W*0.9}"
letters=[E,T,Hh,E,R,E,A,Lr]
def wordmark_paths(x0=0):
    out=[];x=x0
    for f in letters:
        out.append(f(x)); x+=W+SP
    return " ".join(out), x-SP
WM,WMW=wordmark_paths()
def wordmark_svg(color="#EDEFF2", sw=3.2):
    pad=6
    return f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="{-pad} {-pad} {WMW+2*pad} {H+2*pad}" width="{(WMW+2*pad)*3}" height="{(H+2*pad)*3}">
<path d="{WM}" fill="none" stroke="{color}" stroke-width="{sw}" stroke-linecap="butt" stroke-linejoin="miter"/></svg>'''
def lockup_svg(dark=True):
    # mark left, wordmark right
    s=0.62 # mark scale
    mh=256*s
    wx=mh+32; wy=(mh-H*1.0)/2
    total_w=wx+WMW+30; total_h=mh
    bgc="#0A0C0F" if dark else "#F4F5F7"
    txt="#EDEFF2" if dark else "#0D0F12"
    global ACC
    ACC="#C2FF3D" if dark else "#4C8A00"
    return f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="-30 -30 {total_w+60} {total_h+60}" width="{int((total_w+60)*4)}" height="{int((total_h+60)*4)}">{defs()}
<rect x="-30" y="-30" width="{total_w+60}" height="{total_h+60}" fill="{bgc}"/>
<g transform="scale({s})">{mark_group(glow=dark)}</g>
<g transform="translate({wx},{wy})"><path d="{WM}" fill="none" stroke="{txt}" stroke-width="3.2" stroke-linecap="butt"/></g>
</svg>'''
if __name__=="__main__":
    open("ethereal_icon.svg","w").write(icon())
    open("ethereal_mark.svg","w").write(icon(bg=False))
    open("ethereal_wordmark.svg","w").write(wordmark_svg())
    open("ethereal_logo_dark.svg","w").write(lockup_svg(True))
    open("ethereal_logo_light.svg","w").write(lockup_svg(False))
    open("paths.txt","w").write(f"RING={RING}\nWAVE={WAVE}\nWM={WM}\nWMW={WMW}\nH={H}\n")
