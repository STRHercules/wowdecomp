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
shore=scale(np.asarray(L(solid*255).filter(ImageFilter.MaxFilter(5)))!=np.asarray(L(solid*255).filter(ImageFilter.MinFilter(5))))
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
    shore.paste(L(np.where(neutral,(238.-a)*255/238,0)),box)
    added[box[1]:box[3],box[0]:box[2]]=arr(fill)>0
print('black ink coverage',np.mean(arr(shore)[black]>120),'land fill',np.mean(arr(mask)[np.all(rgb==232,2)]>120))



rng=np.random.default_rng(44)
random.seed(110)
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

sea=Image.new('RGB',size,(122,157,154))
tint(sea,(229,200,145),.28+cloud*.33+np.exp(-edge/170)*.75)
tint(sea,(155,91,40),np.exp(-ragged/38)*.82)
tint(sea,(75,39,22),np.clip((9-ragged)/6,0,.86))
# Wind lines fan out across the open sea.
chart=Image.new('L',size)
pen=ImageDraw.Draw(chart)
cx,cy=2420,2295
for k in range(32):
    ang=math.pi*k/16
    pen.line((cx,cy,cx+4100*math.cos(ang),cy+4100*math.sin(ang)),40 if k%2 else 63,1)
for i in range(110,3000,350):
    pen.line((i,0,i,h),26)
for j in range(195,2700,350):
    pen.line((0,j,w,j),26)
sea.paste((98,68,43),(0,0,w,h),chart)
for r in (80,26,9):
    q=arr(blur(mask,r))/255
    tint(sea,(40,91,92),q*.63)
for r in (5,12,21):
    ring=mask.filter(ImageFilter.MaxFilter(2*r+1)) if r==5 else blur(mask,r).point(lambda p:255 if p>44 else 0)
    contour=ImageChops.subtract(ring.filter(ImageFilter.MaxFilter(3)),ring)
    sea.paste((244,223,168),(0,0,w,h),contour.point(lambda p:p*.56))
sea=light(sea,grain+cloud*10)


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
land=Image.new('RGB',size,(224,171,96))
tint(land,(122,139,65),lush)
tint(land,(163,105,67),np.clip((z-70)/270,0,.8))
tint(land,(241,223,182),frost*.87)
tint(land,(255,241,216),np.clip((z-380)/560,0,.92))
dy,dx=np.gradient(z)
land=light(land,grain+cloud*8+np.clip(-(dx+dy)*.78,-43,37))
# Peaks are placed along ridges, with the trees at lower elevations.
d=ImageDraw.Draw(land)
def peak(i,j,s):
    def point(a,b):return (round(i+a*s),round(j+b*s))
    p=point(random.uniform(-.23,.22),-1)
    left=point(-1,.31);right=point(.95,.3)
    ridge=[left,point(-.58,-.08),point(-.47,-.36),p,point(.33,-.56),point(.59,-.12),right]
    crest=[p,point(-.08,-.46),point(.05,-.29),point(-.22,.21)]
    d.polygon(ridge, (235,201,143) if not (frost[j,i]>.6) else (242,228,197))
    d.polygon(crest+ridge[:2:-1],(160,107,69) if not (frost[j,i]>.6) else (159,144,122))
    d.line(ridge,(81,48,29),max(1,round(s/14)))
    d.line(crest,(107,69,44))
    for n in range(4):
        t=n*.12
        d.line([point(.07+t,-.49+t),point(.37+t,.15+t*.2)],(104,66,44))
        d.line([point(-.22-t,-.45+t),point(-.42-t,.09+t*.4)],(174,127,77))
    if (frost[j,i]>.6) or z[j,i]>600:
        d.polygon([p,point(-.3,-.53),point(-.04,-.68),point(.04,-.53),point(.13,-.66),point(.29,-.58)],(255,245,220))
def pine(i,j,s):
    c=random.choice([(79,93,46),(102,110,46),(94,101,53)])
    d.line((i,j,i,j-s),(70,56,32))
    for k in (0,.24):
        t=j-s+s*k
        d.polygon([(i,t),(i-s*.4,t+.59*s),(i,t+.49*s),(i+s*.38,t+.63*s)],c)
        d.line((i,t,i-s*.34,t+s*.54),(190,174,85))
marks=[]
for j in range(15,h-15,12):
    for i in range(15,w-15,15):
        u,v=i+random.randrange(-6,7),j+random.randrange(-5,6)
        if inner[v,u]<.91 or water[v,u]>.3:continue
        if z[v,u]>85 and z[v,u]>np.percentile(z[v-25:v+25,u-25:u+25],72):
            marks.append((v,u,True))
        elif random.random()<lush[v,u]*.86:marks.append((v,u,False))
for j,i,big in sorted(marks):
    if big:peak(i,j,random.uniform(9,16))
    else:
        for k in range(6):pine(i+random.randint(-8,8),j+random.randint(-6,6),random.uniform(6,12))
land=light(land,grain*.62)
tint(land,(248,210,132),np.clip((1-inner)*1.8,0,1))
tint(land,(78,121,124),np.clip((water-.4)*3,0,.96)*(inner>.90))
sea.paste(land,mask=mask)
shore.paste(255,mask=L(black*255))
assert np.all(arr(shore)[black]==255)
sea.paste((53,34,22),(0,0,w,h),shore)


ink=(57,34,22)
gold=(226,175,90)
cream=(251,225,175)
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
    for sign,col in [(-1,cream),(1,ink if k!=0 else (139,52,31))]:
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
text(742,586,'N o r t h e r n   S e a',24,'mm','palai',(34,64,66))
text(992,1230,'T h e   G r e a t   S e a',27,'mm','palai',(34,64,66))
sea.paste(cream,(0,0,w,h),blur(halo,3).point(lambda p:p*.94))
sea.paste(glyphs,mask=glyphs.getchannel('A'))
sea.save(root/'great-sea-151.png')
sea.resize((1486,1336),Image.Resampling.LANCZOS).save(work/'atlas-proof.png')
sea.paste((222,15,20),(0,0,w,h),L(black*255))
sea.save(root/'great-sea-151-fit.png')

