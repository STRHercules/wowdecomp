"""Rebuild the 151-row parchment plate from the template's local grid data."""
from pathlib import Path
import numpy as np, json,sys,math,random
from PIL import Image, ImageFont, ImageFilter, ImageDraw, ImageChops
root=Path(__file__).resolve().parent
work=root.parents[1]/'build/great-sea-measure'
template=Image.open(root/'coastline-template-151-ingame.png').convert('RGB')
size=w,h=template.size
cache=work/'atlas151.npz'
if not cache.exists():
    # Capture the preview renderer's pre-lettering plate and label coordinates.
    src=(root/'render_preview.py').read_text()
    src=src[:src.index('if LEGEND:')]
    src=src.replace('D.multiline_text((x, y), t,','names_out.append((x,y,t,size,"mm")); D.multiline_text((x, y), t,').replace('D.text((x, y), name,','names_out.append((x,y,name,30,anchor)); D.text((x, y), name,')
    sys.argv=['render_preview.py','unused.png','--template']
    env=dict(__file__=str(work/'render_preview.py'),names_out=[])
    exec(src,env)
    np.savez(cache,solid=env['solid'],z=env['Z'],wet=~env['land'],labels=json.dumps(env['names_out']))
data=np.load(cache)
solid=data['solid']
labels=json.loads(str(data['labels']))
def L(a):return Image.fromarray(np.clip(a,0,255).astype('uint8'))
def arr(im):return np.asarray(im,dtype='f')
def blur(im,r):return im.filter(ImageFilter.GaussianBlur(r))
def scale(mask):return L(mask*255).resize(size,Image.Resampling.LANCZOS)
mask=scale(solid)
rgb=np.asarray(template)
black=rgb.max(2)<12
# Two additions are only available in the supplied plate, outside the older grid cache.
labels.append((2940,1968,'Zephras Isle',36,'mm'))
added=np.zeros((h,w),bool)
for box in [(1230,884,1370,1010),(160,2200,700,2640)]:
    tile=template.crop(box)
    grey=np.asarray(tile)
    neutral=grey.max(2)==grey.min(2)
    a=grey[:,:,0]
    region=L(((a<246)&neutral)*255).copy()
    ImageDraw.floodfill(region,(0,0),128)
    fill=L((arr(region)!=128)*255)
    if box[0]==160:
        ImageDraw.Draw(fill).rectangle((365-160,2400-2200,483-160,2435-2200),255)
    assert fill.getpixel((0,0))==0 and fill.getpixel((fill.width//2,fill.height//2))==255
    mask.paste(fill,box)
    added[box[1]:box[3],box[0]:box[2]]=arr(fill)>0
rng=np.random.default_rng(911)
random.seed(77)
def noise(n,m=None):
    return arr(Image.fromarray(rng.standard_normal((max(2,h//(m or n)),max(2,w//n)),dtype='f')).resize(size,Image.Resampling.BICUBIC))
def tint(im,c,alpha):im.paste(c,(0,0,w,h),L(alpha*255))
def light(im,a):return Image.merge('RGB',[L(arr(c)+a) for c in im.split()])
x=np.arange(w,dtype='f')[None,:]
y=np.arange(h,dtype='f')[:,None]
edge=np.minimum(np.minimum(x,w-1-x),np.minimum(y,h-1-y))
cloud=noise(270)*.5+noise(90)*.32+noise(36)*.18
grain=noise(1)*5+noise(3)*3+noise(10)*3+noise(18,2)*2.5
ragged=edge+noise(23)*3+noise(6)*1.7+noise(2)*.8

# Unprinted vellum serves as the sea. No outline, bathymetry or coast effects.
cx,cy=2420,2295
sea=Image.new('RGB',size,(234,216,179))
tint(sea,(178,139,95),np.clip(.12+.13*cloud+np.exp(-edge/128)*.66,0,1))
tint(sea,(112,72,41),np.exp(-ragged/27)*.79)
tint(sea,(63,39,21),np.clip((10-ragged)/7,0,.90))
# Fibres, deposits and irregular creases in the paper.
surface=grain*.83+cloud*10+noise(75,2)*1.6+noise(2,33)*1.3
for axis,pos in [(x,729),(x,1490),(x,2227),(y,887),(y,1784)]:
    gap=axis-pos+noise(180)*3+noise(13)*.7
    strength=np.clip(.48+noise(150)*.4,0,1)
    surface+=strength*(13*np.exp(-abs(gap+3)/3)-20*np.exp(-abs(gap)/2)-7*np.exp(-abs(gap)/16))
spots=Image.new('L',size)
dot=ImageDraw.Draw(spots)
for k in range(3200):
    i=random.randrange(w);j=random.randrange(h)
    r=random.choice([.4,.6,1,1,1.4,2,3,5])
    if edge[j,i]>170 and random.random()<.78:continue
    dot.ellipse((i-r,j-r,i+r,j+r),random.randint(7,53))
surface-=arr(blur(spots,2.5))*(.19+.68*np.exp(-edge/64))
z=arr(Image.fromarray(np.maximum(data['z'],0)).resize(size))
water=arr(blur(scale(data['wet']&solid),1.15))/255
inner=arr(blur(mask,5))/255
z=z.copy()
z[added]=np.clip((noise(49)*105+noise(18)*33+145)*inner,0,500)[added]
cold=((x>780)&(x<1350)&(y<610))|((x<440)&(y>2180)&(y<2390))
dry=((x<780)&(y>1130)&(y<1580))|((x<600)&(y>2390))|((x>2020)&(y<270))
z[(x>420)&(x<550)&(y>795)&(y<903)]*=.055
frost=arr(blur(L(cold*255),30))/255
frost=np.clip(frost+cloud*.19,0,1)
lush=np.clip(.65+noise(70)*.31+noise(24)*.21-z/520-dry*.48-frost*.52,0,1)
land=Image.new('RGB',size,(178,142,99))
tint(land,(112,88,58),lush*.54)
tint(land,(210,180,136),frost*.54)
tint(land,(235,211,172),np.clip((z-175)/790,0,.47))
dy,dx=np.gradient(z)
land=light(land,np.clip(-(dx+dy)*.48,-26,20)+noise(23)*4)
# Etched ridge lines, with broken hatching on the shaded slopes.
d=ImageDraw.Draw(land)
def peak(i,j,s):
    slope=random.uniform(.7,1.25)
    def pt(a,b):return round(i+a*s*slope),round(j+b*s)
    apex=random.uniform(-.23,.22)
    ridge=[pt(-1,.18),pt(-.67,-.08),pt(-.53,-.35),pt(-.4,-.42),pt(apex,-1),
           pt(.3,-.62),pt(.46,-.52),pt(.69,-.13),pt(1,.14)]
    d.polygon(ridge+[pt(.15,.03),pt(-.4,.13)],(207,174,128) if frost[j,i]<.5 else (224,201,161))
    d.line(ridge,(73,46,28),width=1)
    d.line([ridge[4],pt(-.07,-.58),pt(.04,-.39),pt(-.18,.04)],(110,78,49))
    for k in range(6):
        t=k*.105
        d.line([pt(.01+t,-.64+t*.83),pt(.23+t,random.uniform(-.09,.14))],(119,84,53))
    for k in range(3):
        t=k*.14
        d.line([pt(-.24-t,-.41+t),pt(-.45-t,.02+t*.28)],(164,122,81))
def pine(i,j,s):
    c=random.choice([(87,65,42),(115,84,56),(100,76,51)])
    d.line((i,j,i,j-s),c)
    for k in range(3):
        t=j-s+s*.2*k
        d.line([(i-s*(.17+.08*k),t+s*.36),(i,t),(i+s*(.17+.08*k),t+s*.36)],c)
marks=[]
for j in range(15,h-15,12):
    for i in range(15,w-15,15):
        u,v=i+random.randrange(-6,7),j+random.randrange(-5,6)
        if inner[v,u]<.91 or water[v,u]>.3:continue
        if z[v,u]>85 and z[v,u]>np.percentile(z[v-25:v+25,u-25:u+25],72):
            marks.append((v,u,True))
        elif random.random()<lush[v,u]*.86:marks.append((v,u,False))
for j,i,big in sorted(marks):
    if big:peak(i,j,random.uniform(11,20))
    else:
        for k in range(6):pine(i+random.randint(-8,8),j+random.randint(-6,6),random.uniform(6,12))
land.paste((218,200,168),(0,0,w,h),L(np.clip((water-.4)*3,0,.94)*(inner>.90)*255))
sea.paste(land,mask=mask)
sea=light(sea,surface)
ink=(57,34,22)
gold=(182,144,97)
cream=(238,219,184)
def font(pt,face='palab'):return ImageFont.truetype('C:/Windows/Fonts/'+face+'.ttf',pt)
d=ImageDraw.Draw(sea)
def radial(angle,r):return round(cx+math.sin(angle)*r),round(cy-math.cos(angle)*r)
def ring(r,col,width=1):
    d.ellipse((cx-r,cy-r,cx+r,cy+r),outline=col,width=width)
for r in (107,111,129,132,136):ring(r,ink,2 if r==132 else 1)
for k in range(120):
    angle=k*math.pi/60
    d.line((radial(angle,113 if k%5==0 else 121),radial(angle,128)),ink,2 if k%5==0 else 1)
for k in [*range(1,16,2),*range(2,16,4),*range(0,16,4)]:
    a=k*math.pi/8
    length=85 if k%2 else 123 if k%4 else 164
    tip=radial(a,length)
    for sign,col in [(-1,cream),(1,ink if k!=0 else (113,66,38))]:
        d.polygon([(cx,cy),radial(a+sign*.65,length*.21),tip],col,ink)
for k,c in enumerate('NESW'):
    d.text(radial(k*math.pi/2,187),c,ink,font(30),'mm')
d.ellipse((cx-19,cy-19,cx+19,cy+19),gold,ink,3)
ring(13,ink,2)
d.ellipse((cx-6,cy-6,cx+6,cy+6),ink)
# Names are anchored to the full 6720 by 6040 survey.
halo=Image.new('L',size)
glyphs=Image.new('RGBA',size)
typepen=ImageDraw.Draw(glyphs)
boxes=[]
def text(u,v,word,pt,anchor='mm',face='palab',color=ink):
    f=font(pt,face)
    l,t,r,b=typepen.textbbox((u,v),word,f,anchor)
    u+=max(14-l,0)-max(0,r-w+14)
    for offset in [0,-5,5,-10,10,-16,16,-23,23,-32,32]:
        l,t,r,b=typepen.textbbox((u,v+offset),word,f,anchor)
        if not any(r+3>aa and l<cc+3 and t<dd+3 and b+3>bb for aa,bb,cc,dd in boxes):break
    boxes.append((l,t,r,b))
    ImageDraw.Draw(halo).text((u,v+offset),word,255,f,anchor,stroke_width=max(3,pt//6))
    typepen.text((u,v+offset),word,color,f,anchor)
for u,v,name,sz,anchor in labels:
    if name=='The Waking Shores' and anchor=='rm':continue
    text(round(u*w/6720),round(v*h/6040),name.upper() if sz>=64 else name,{30:15,36:19,64:27,80:36}[sz],anchor,'palai' if name=='unnamed isle' else 'palab')
text(742,586,'N o r t h e r n   S e a',24,'mm','palai',(89,64,43))
text(992,1230,'T h e   G r e a t   S e a',27,'mm','palai',(89,64,43))
sea.paste(cream,(0,0,w,h),blur(halo,3).point(lambda p:p*.85))
sea.paste(glyphs,mask=glyphs.getchannel('A'))
assert sea.size==template.size
sea.save(root/'great-sea-151-sepia.png')
sea.resize((1335,1200),Image.Resampling.LANCZOS).save(work/'sepia-proof.png')
