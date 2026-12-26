# Иконка и баннер для CIA из карты
from PIL import Image, ImageDraw, ImageFont
import os
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
m = Image.open('/home/claude/front2014_map.png').convert('RGB')
f = lambda s: ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf', s)
ic = m.crop((150, 150, 750, 750)).resize((48, 48)); d = ImageDraw.Draw(ic)
d.rectangle((0, 33, 47, 47), fill=(20, 22, 30)); d.text((10, 34), '2014', font=f(11), fill=(245, 210, 110))
ic.save('cia/icon.png')
b = m.crop((0, 100, 1024, 612)).resize((256, 128)); d = ImageDraw.Draw(b)
d.rectangle((0, 96, 255, 127), fill=(20, 22, 30)); d.text((52, 100), 'ФРОНТ 2014', font=f(20), fill=(245, 210, 110))
b.save('cia/banner.png')
