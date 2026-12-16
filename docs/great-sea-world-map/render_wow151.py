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

# Assemble water only from open-water patches of the supplied artwork.
ref=Image.open(root/'wow-style-reference.png').convert('RGB')
sea=Image.new('RGB',size,(151,140,112))
boxes=[(215,60,294,161),(241,145,320,246),(244,275,323,376),(521,351,600,452),(535,387,614,488),(167,48,246,149)]
def feather(width,height,r):
    yy,xx=np.mgrid[:height,:width]
    return L(np.minimum(np.minimum(xx,width-1-xx),np.minimum(yy,height-1-yy))*255/r)
jitter=random.Random(551)
for j in range(-175,h,252):
    for i in range(-120,w,192):
        tile=ref.crop(random.choice(boxes))
        matte=feather(jitter.randint(316,424),jitter.randint(404,470),96)
        if jitter.random()<.5:tile=tile.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
        if random.random()<.5:tile=tile.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        if random.random()<.5:tile=tile.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
        sea.paste(tile.resize(matte.size,Image.Resampling.LANCZOS),(i+jitter.randint(-36,36),j+jitter.randint(-41,41)),matte)
tint(sea,(116,161,162),np.clip(.12+cloud*.28,0,.54))
tint(sea,(161,124,78),np.clip(.09-cloud*.23,0,.47))
tint(sea,(118,72,16),.92*np.exp(-edge/136))
tint(sea,(58,28,6),np.clip(.85*np.exp(-ragged/37),0,1))
tint(sea,(27,12,6),np.clip((11-ragged)/8,0,.97))
# The two metal corner ornaments sit well clear of the world geography.
for corner in (0,1):
    patch=ref if not corner else ref.transpose(Image.Transpose.ROTATE_180)
    patch=patch.crop((0,0,182,182)).resize((491,491),Image.Resampling.LANCZOS)
    yy,xx=np.mgrid[:491,:491]/2.7
    alpha=L(255*np.clip((183-np.maximum(xx,yy))/17,0,1)*np.clip((222-xx-yy)/36,0,1)*np.clip((79-np.minimum(xx,yy))/27,0,1))
    if corner:
        patch=patch.transpose(Image.Transpose.ROTATE_180)
        alpha=alpha.transpose(Image.Transpose.ROTATE_180)
    sea.paste(patch,(w-491,h-491) if corner else (0,0),alpha)
# Whirlpool clipped to the open channel between the islands.
vortex=ref.crop((325,208,414,297)).resize((254,254),Image.Resampling.LANCZOS)
yy,xx=np.mgrid[:254,:254]
alpha=L(255*np.clip((126-np.hypot(xx-126,yy-132))/31,0,1))
sea.paste(vortex,(1230,1001),alpha)
surface=noise(43,3)*3.6+grain*.93+noise(2)*3+cloud*7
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
land=Image.new('RGB',size,(226,192,84))
tint(land,(179,164,51),lush*.74)
tint(land,(249,219,130),frost*.62)
tint(land,(196,133,48),np.clip(z/1050,0,.5))
dy,dx=np.gradient(z)
land=light(land,np.clip(-(dx+dy)*.42,-21,18)+noise(25)*5)
base=land.copy()
# Etched ridge lines, with broken hatching on the shaded slopes.
d=ImageDraw.Draw(land)
def peak(i,j,s):
    slope=random.uniform(.7,1.25)
    def pt(a,b):return round(i+a*s*slope),round(j+b*s)
    apex=random.uniform(-.23,.22)
    ridge=[pt(-1,.18),pt(-.67,-.08),pt(-.53,-.35),pt(-.4,-.42),pt(apex,-1),
           pt(.3,-.62),pt(.46,-.52),pt(.69,-.13),pt(1,.14)]
    d.polygon(ridge+[pt(.15,.03),pt(-.4,.13)],(226,184,92) if frost[j,i]<.5 else (236,199,110))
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
        elif random.random()<lush[v,u]*.26:marks.append((v,u,False))
for j,i,big in sorted(marks):
    if big:peak(i,j,random.uniform(10,17))
    else:
        for k in range(6):pine(i+random.randint(-8,8),j+random.randint(-6,6),random.uniform(6,12))
land=Image.blend(base,land,.78)
# Pigment darkens only inside the land stencil.
shade=np.maximum(0,1-arr(blur(mask,15))/255)
tint(land,(154,79,17),np.minimum(.8,shade*1.44))
tint(land,(78,38,10),np.clip((1-inner)*1.9,0,.93))
watermask=np.clip((water-.42)*3.8,0,1)*(inner>.91)
tint(land,(117,72,28),arr(blur(L(watermask*255),3))/255)
land.paste(sea,mask=L(watermask*240))
sea.paste(land,mask=mask)
sea=light(sea,surface)
# Letterspaced capitals in dark umber with a warm reserve beneath the ink.
ink=(79,35,13)
def font(pt,face='palab'):return ImageFont.truetype('C:/Windows/Fonts/'+face+'.ttf',pt)
major=[
(1050,362,46,['NORTHREND']),(2147,347,44,['DRAGON','ISLES']),
(595,1194,47,['KALIMDOR']),(2515,1257,44,['EASTERN','KINGDOMS']),
(1680,933,38,['BROKEN','ISLES']),(1320,1407,38,['ZANDALAR']),
(1712,1394,39,['KUL','TIRAS']),(865,1857,33,['KHAZ','ALGAR']),
(1392,1965,40,['PANDARIA']),(424,2416,47,['DRAENOR'])]
boxes=[]
def write_major():
    typeplate=Image.new('L',size)
    d=ImageDraw.Draw(typeplate)
    for u,v,pt,lines in major:
        for n,line in enumerate(lines):
            f=font(pt)
            gap=round(pt*.135)
            yy=round(v+(n-(len(lines)-1)/2)*pt*1.16)
            linew=sum(f.getlength(c) for c in line)+(len(line)-1)*gap
            left=u-linew/2
            boxes.append((left-4,yy-pt*.48,left+linew+4,yy+pt*.48))
            for c in line:
                d.text((round(left),yy),c,255,f,'lm')
                left+=f.getlength(c)+gap
    glow=blur(typeplate.filter(ImageFilter.MaxFilter(13)),9).point(lambda p:min(178,p*.94))
    sea.paste((252,224,173),(0,0,w,h),glow)
    sea.paste((254,232,185),(0,0,w,h),blur(typeplate.filter(ImageFilter.MaxFilter(3)),1).point(lambda p:p*.68))
    sea.paste(ink,(0,0,w,h),typeplate)
write_major()
def save(suffix):
    sea.save(root/('great-sea-151-wow'+suffix+'.png'))
    sea.resize((1190,1069),Image.Resampling.LANCZOS).save(work/('wow-proof'+suffix+'.png'))
save('')
minor=Image.new('L',size)
pen=ImageDraw.Draw(minor)
for u,v,name,sz,anchor in labels:
    if sz>=64 or (name=='The Waking Shores' and anchor=='rm'):continue
    u,v=round(u*w/6720),round(v*h/6040)
    f=font(20 if sz==36 else 16,'palai' if name=='unnamed isle' else 'palab')
    l,t,r,b=pen.textbbox((u,v),name,f,anchor)
    u+=max(16-l,0)-max(0,r-w+16)
    for offset in [0,-7,7,-14,14,-21,21,-28,28,-36,36,-45,45,-57,57,-71,71]:
        l,t,r,b=pen.textbbox((u,v+offset),name,f,anchor)
        if not any(r+3>aa and l<cc+3 and t<dd+4 and b+4>bb for aa,bb,cc,dd in boxes):break
    boxes.append((l,t,r,b))
    pen.text((u,v+offset),name,255,f,anchor)
sea.paste((255,229,183),(0,0,w,h),blur(minor.filter(ImageFilter.MaxFilter(9)),4))
sea.paste((54,25,11),(0,0,w,h),minor)
save('-named')
