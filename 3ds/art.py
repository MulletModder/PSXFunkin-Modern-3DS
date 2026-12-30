# banner, icon and bottom screens; needs logoBumpin.png and the icons folder from the game
import sys
from PIL import Image, ImageDraw, ImageFont
import numpy as np
L,I=sys.argv[1:3]; F='/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
logo=Image.open(L).convert('RGBA').crop((904,0,1843,703)); logo=logo.crop(logo.getbbox())
ic=lambda n: Image.open(f'{I}/icon-{n}.png').convert('RGBA').crop((0,0,150,150))
def fit(i,h): return i.resize((round(i.width*h/i.height),h),Image.LANCZOS)
b=Image.new('RGBA',(256,128)); l=fit(logo,124); b.alpha_composite(fit(ic('bf'),78),(184,50)); b.alpha_composite(fit(ic('pico'),78).transpose(Image.FLIP_LEFT_RIGHT),(0,50)); b.alpha_composite(l,(128-l.width//2,2)); b.save('cia/banner.png')
i=Image.new('RGBA',(48,48),(249,207,81,255)); i.alpha_composite(fit(ic('pico'),46),(1,1)); i.save('cia/icon48.png')
def screen(name,title,lines):
    im=Image.new('RGBA',(320,240)); d=ImageDraw.Draw(im)
    for y in range(240): d.line((0,y,320,y),fill=(34+y//9,18+y//20,52+y//5,255))
    l=fit(logo,96); im.alpha_composite(l,(160-l.width//2,6)); y=114
    d.text((160,y),title,font=ImageFont.truetype(F,15),fill=(255,205,70),anchor='mm'); y+=23
    for t in lines: d.text((160,y),t,font=ImageFont.truetype(F,12),fill='white',anchor='mm'); y+=18
    im=im.convert('RGB'); im.save(f'build/{name}.png')
    a=np.asarray(im).astype(np.uint16); v=((a[...,0]>>3)<<11)|((a[...,1]>>2)<<5)|(a[...,2]>>3)
    v[::-1].T.astype('<u2').tofile(f'romfs/{name}.bin')
screen('bottom','Funkin PSX',['Notes: + Control Pad or A B X Y','B or START: choose      A: back','START: pause, or skip a cutscene','SELECT in Freeplay: characters','HOME: leave the game','Runs on PCSX ReARMed (GPL)'])
screen('nosound','No sound: one step is missing',['Hold L, press Down and SELECT together,','then Miscellaneous options >','Dump DSP firmware.','Then start this game again.'])
screen('error','The game could not start',['Press START to close.','Please send the file','/3ds/FunkinPSX/log.txt','from the SD card.'])
