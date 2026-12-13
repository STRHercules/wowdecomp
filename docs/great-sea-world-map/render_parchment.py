"""Render from the local handoff's installed-grid projection. Run from repository root."""
from pathlib import Path
import sys, json
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageOps
here=Path(__file__).resolve().parent
work=here.parents[1]/'build/great-sea-measure'
cache=work/'parchment-source.npz'
def prepare():
    # Use the handoff's original grid loader and label placement, before rasterizing text.
    src=(here/'render_preview.py').read_text()
    header=src[:src.index('if "--mask"')]
    names=src[src.index('F = lambda'):src.index('for t, x, y in (("The Great Sea"')]
    names=names.replace('D.multiline_text((x, y), t,','labels.append((x,y,t,size,"mm")); D.multiline_text((x, y), t,').replace('D.text((x, y), name,','labels.append((x,y,name,30,anchor)); D.text((x, y), name,')
    env=dict(__file__=str(work/'render_preview.py'),labels=[],INK=0,HALO=255,
             D=ImageDraw.Draw(Image.new('RGB',(1,1))))
    sys.argv=[sys.argv[0],'unused.png']
    exec(header+names,env)
    np.savez(cache,z=env['Z'],land=env['land'],names=json.dumps(env['labels']))
if not cache.exists() or '--refresh' in sys.argv: prepare()
data=np.load(cache)
labels=json.loads(str(data['names']))


rng=np.random.default_rng(573)
size=(4096,3072)
w,h=size
ref=Image.open(here/'parchment-draft-2.webp').convert('RGB')
paper=Image.open(here/'parchment-draft-1.webp').convert('RGB')
def gray(a):
    return Image.fromarray(np.clip(a,0,255).astype('uint8'))
def blur(im,r):
    return im.filter(ImageFilter.GaussianBlur(r))
def field(step):
    return np.asarray(Image.fromarray(rng.standard_normal((h//step,w//step),dtype='f')).resize(size,Image.Resampling.BICUBIC))
def tint(im,color,f):
    im.paste(color,(0,0,w,h),gray(f*255))
# Assemble open water from clean sections of the two drafts, retaining aged edges.
sea=Image.new('RGB',ref.size,(161,153,132))
for j in range(-80,1086,67):
    for i in range(-80,1448,75):
        patch=rng.choice([0,1])
        tile=[ref,paper][patch].crop((702,100,832,222))
        if rng.random()<.5: tile=ImageOps.mirror(tile)
        if rng.random()<.5: tile=ImageOps.flip(tile)
        mask=Image.new('L',tile.size)
        ImageDraw.Draw(mask).rectangle((13,13,117,109),255)
        sea.paste(tile,(i,j),blur(mask,7))
sea=sea.resize(size,Image.Resampling.LANCZOS)
x=np.arange(w,dtype='f')[None,:]*1448/w
y=np.arange(h,dtype='f')[:,None]*1086/h
edge=np.minimum(np.minimum(x,1448-x),np.minimum(y,1086-y))
# Keep the original compass and distress, clearing all previous names and scale.
frame=Image.new('L',ref.size)
d=ImageDraw.Draw(frame)
d.rectangle((0,0,1447,1085),outline=255,width=12)
for box in [(0,0,282,199),(114,0,438,92),(0,851,308,1085),(0,804,87,1085),(220,967,535,1085),(1292,0,1447,268),(1150,831,1447,978),(878,932,1015,1085)]:
    d.rectangle(box,255)
d.rectangle((0,1056,1447,1085),255)
d.rectangle((1413,0,1447,258),255)
d.rectangle((1436,275,1447,1085),255)
m=np.asarray(blur(frame,8).resize(size))
sea.paste(ref.resize(size,Image.Resampling.LANCZOS),mask=gray(np.maximum(m,np.clip((12-edge)*60,0,255))))
wash=field(380)*11+field(165)*7+field(53)*4+field(12)*2+field(3)*3+field(1)*3
coast=np.clip(1-edge/155+.1*field(85),0,1)*(1-m/255.)
tint(sea,(196,139,72),coast*.76)
# Silver blue water with a warmer patina along the perimeter.
tint(sea,(78,112,120),np.clip((edge-25)/180,0,1)*.33*(1-m/255.))
def light(im,values):
    return Image.merge('RGB',[gray(np.asarray(c)+values) for c in im.split()])
sea=light(sea,wash)
raw=data['land']
mask=Image.fromarray(raw.astype('uint8')*255).resize(size,Image.Resampling.LANCZOS)
mask=blur(mask.filter(ImageFilter.MedianFilter(5)),1.32).point(lambda p: max(0,min(255,2*p-128)))
# Preserve isolated rocks that smoothing would erase, at their grid coordinates.
samples=raw[::4,::4]
coarse=mask.resize((1680,1260),Image.Resampling.BOX)
missing=samples & (np.asarray(coarse.filter(ImageFilter.MaxFilter(5)))<128)
rocks=ImageDraw.Draw(mask)
for row,col in zip(*np.nonzero(missing)):
    cx,cy=round((col+.5)*w/1680),round((row+.5)*h/1260)
    rocks.ellipse((cx-2,cy-2,cx+2,cy+2),255)
z=np.asarray(Image.fromarray(np.maximum(data['z'],0)).resize(size))
a=np.asarray(mask,dtype='f')/255
near=np.asarray(blur(mask,26),dtype='f')/255
sea=light(sea,-near*85+np.asarray(blur(mask,6),dtype='f')*.26)
# Use the same coastline for the keyline, the coastal washes and the plate.
outer=mask.filter(ImageFilter.MaxFilter(3))
inner=mask.filter(ImageFilter.MinFilter(3))
tint(sea,(92,122,136),np.clip(near*1.3,0,.83))
ink=Image.new('RGB',size,(55,32,17))
tint(ink,(75,89,86),np.clip((near-.48)*4,0,1))
sea.paste(ink,mask=outer)
land=Image.new('RGB',size,(228,176,97))
snow=(x>365)&(x<690)&(y<290)
west=(x<395)&(y>347)&(y<790)
east=(x>1110)&(x<1320)&(y>408)&(y<820)
green=np.clip(.48+field(96)*.3+field(37)*.19-z/1000,0,1)
tint(land,(143,144,56),green*(.38+.65*(west|east)))
tint(land,(248,219,161),np.clip(z/750,0,.65))
tint(land,(230,218,192),snow*.78)
tint(land,(255,248,228),np.clip((z-300)/450,0,.75)*snow)
dy,dx=np.gradient(z)
land=light(land,wash*.66+np.clip(-(dx+dy)*1.05,-35,28)+field(2)*3)
# Feathered engravings, placed at high points and wooded lowlands.
def stamp(box,scale):
    crop=ref.crop(box)
    sw,sh=[round(k*scale) for k in crop.size]
    yy,xx=np.mgrid[-1:1:complex(sh),-1:1:complex(sw)]
    alpha=gray((1-xx**2-yy**2)*375)
    return crop.resize((sw,sh),Image.Resampling.LANCZOS),alpha
peaks=[(273,396,356,455),(453,131,583,186),(1017,207,1114,258),(595,885,685,928),(1168,648,1225,693)]
trees=[(286,554,323,606),(1212,472,1252,538),(1146,722,1219,752),(206,617,248,668),(462,181,516,229)]
spots=[]
for j in range(30,h-30,30):
    for i in range(30,w-30,36):
        u,v=i+rng.integers(-12,13),j+rng.integers(-9,10)
        if a[v,u]<.9 or near[v,u]<.64: continue
        high=z[v,u]>np.percentile(z[v-56:v+56,u-56:u+56],76) and z[v,u]>65
        if high:
            box=peaks[1] if snow[v,u] else peaks[rng.choice([0,2,3,4])]
            scale=rng.uniform(1.05,1.66)
        elif green[v,u]>.27 and rng.random()<.75:
            box=trees[rng.integers(len(trees))]
            scale=rng.uniform(.95,1.4)
        else: continue
        pic,alpha=stamp(box,scale)
        spots.append((v,u,pic,alpha))
for v,u,pic,alpha in sorted(spots):
    loc=(u-pic.width//2,v-pic.height//2)
    if pic.width>90:
        ground=land.crop((*loc,loc[0]+pic.width,loc[1]+pic.height))
        detail=np.asarray(pic.convert('L'),dtype='f')
        pic=Image.blend(pic,light(ground,(detail-detail.mean())*.85),.62)
    land.paste(pic,loc,alpha)
land=light(land,field(1)*3)
sea.paste(land,mask=inner)


# Lettering with a soft paper reserve.
halo=Image.new('L',size)
typeplate=Image.new('RGBA',size)
D=ImageDraw.Draw(typeplate)
boxes=[]
def letter(u,v,name,pts,anchor='mm',italic=False):
    font=ImageFont.truetype('C:/Windows/Fonts/'+('palai' if italic else 'palab')+'.ttf',pts)
    box=D.textbbox((u,v),name,font,anchor)
    u+=max(19-box[0],0)-max(box[2]-w+19,0)
    for offset in [0,-8,8,-17,17,-27,27,-40,40]:
        l,t,r,b=D.textbbox((u,v+offset),name,font,anchor)
        if not any(l<rr+5 and ll<r+5 and t<bb+4 and tt<b+4 for ll,tt,rr,bb in boxes): break
    boxes.append((l,t,r,b))
    xy=(u,v+offset)
    ImageDraw.Draw(halo).text(xy,name,255,font,anchor,stroke_width=max(4,pts//6))
    D.text(xy,name,(46,28,20) if not italic else (41,42,34),font,anchor)
for u,v,name,sz,anchor in labels:
    if name=='unnamed isle' or (name=='The Waking Shores' and anchor=='rm'): continue
    if name=='The Lost Isles': u,v=2040,2689
    letter(round(u*w/6720),round(v*h/5040),name.upper() if sz>=64 else name,
           {80:58,64:40,36:27,30:22}[sz],anchor)
letter(1535,1600,'T h e   G r e a t   S e a',44,italic=True)
letter(1010,812,'N o r t h e r n   S e a',35,italic=True)
sea.paste((255,231,186),(0,0,w,h),blur(halo,6).point(lambda p:p*.89))
sea.paste(typeplate,mask=typeplate.getchannel('A'))
sea.save(here/'parchment-draft-3.png')
sea.resize(ref.size,Image.Resampling.LANCZOS).save(work/'proof.png')
truth=np.load(work/'parchment-land.npy')
target=(1680,1260)
art=np.asarray(mask.resize(target,Image.Resampling.BOX))>=128
print('IoU',np.sum(art&truth)/np.sum(art|truth))
actual=Image.fromarray(truth.astype('uint8')*255).resize(size,Image.Resampling.NEAREST)
from PIL import ImageChops
line=ImageChops.subtract(actual.filter(ImageFilter.MaxFilter(3)),actual.filter(ImageFilter.MinFilter(3)))
sea.paste((232,25,18),(0,0,w,h),line)
sea.save(here/'parchment-draft-3-fit.png')


# Test both directions on the 10-sample-per-tile reference grid.
def unmatched(source,dest):
    y,x=np.where(source & ~dest)
    found=np.zeros(len(y),bool)
    for j in range(-5,6):
        for i in range(-5,6):
            if i*i+j*j<=25:
                found |= dest[(y+j)%1260,(x+i)%1680]
    return len(y)-found.sum(), list(zip(x[~found].tolist(),y[~found].tolist()))[:10]
print('Over half a tile from land, reference and plate:',unmatched(truth,art),unmatched(art,truth))
