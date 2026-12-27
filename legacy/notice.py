from PIL import Image, ImageDraw, ImageFont

def generate():
    # Render only the startup instructions. The guest needs no font library.
    with open("notice.h","w",encoding="ascii") as out:
        for name,lines in [
            ("launch",["UMK3  /  iOS", "Aguardando o jogo x64", "Se abriu pelo menu do Chimera, feche esta janela.", "Na pasta do Chimera, execute Jogar UMK3.cmd."]),
            ("loading",["UMK3  /  iOS", "Carregando o jogo", "O jogo x64 foi iniciado.", "A primeira imagem pode levar alguns segundos."])]:
            mask=Image.new("1",(960,240))
            draw=ImageDraw.Draw(mask)
            for line,y,size in zip(lines,[24,79,151,190],[22,40,23,23]):
                font=ImageFont.truetype("C:/Windows/Fonts/segoeuib.ttf",size)
                draw.text((480,y),line,fill=1,font=font,anchor="mt")
            print("static const unsigned char "+name+"[]={",file=out)
            for i in range(0,len(mask.tobytes()),120):
                print(",".join(map(str,mask.tobytes()[i:i+120]))+",",file=out)
            print("};",file=out)
